/* tests/test_espresso_dom.c — Live dual-arch Espresso JS + Hypertext DOM integration test */
#include "hypertext.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* ------------------------------------------------------------------------- */
/* Espresso freestanding C ABI declarations (tests/espresso_c_abi.asm)       */
/* ------------------------------------------------------------------------- */

#define ESP_VM_SIZE       768u
#define ESP_HEAP_BYTES    (2u * 1024u * 1024u)

#define ESP_VAL_UNDEFINED 0xFFF9000000000000ULL
#define ESP_VAL_NULL      0xFFF9000000000001ULL
#define ESP_VAL_FALSE     0xFFF9000000000002ULL
#define ESP_VAL_TRUE      0xFFF9000000000003ULL
#define ESP_TAG_INT32     0xFFFA000000000000ULL
#define ESP_TAG_STRING    0xFFFB000000000000ULL
#define ESP_TAG_MASK      0xFFFF000000000000ULL

typedef struct {
    uint64_t val;
    int32_t status;
} espresso_res_t;

typedef struct {
    uint32_t native_id;
    uint32_t argc;
    uint64_t this_val;
    uint64_t *argv;
    uint32_t is_ctor;
    uint32_t _pad0;
} espresso_host_native_desc_t;

HT_STATIC_ASSERT(sizeof(espresso_res_t) == 16, "espresso_res_t must be 16 bytes");
HT_STATIC_ASSERT(sizeof(espresso_host_native_desc_t) == 32, "HostNativeDesc must be 32 bytes");

extern int32_t espresso_init(void *vm, uint8_t *heap_ptr, uint64_t heap_bytes);
extern espresso_res_t espresso_eval(void *vm, const uint8_t *src, uint64_t len,
                                    uint32_t strict, uint32_t is_module);
extern int32_t espresso_run_jobs(void *vm);
extern void espresso_destroy(void *vm);
extern void espresso_set_host_ctx(void *vm, uint64_t ctx);
extern uint64_t espresso_get_host_ctx(const void *vm);
extern void espresso_set_host_native_hook(void *vm, uint64_t fn_ptr);
extern int32_t espresso_register_native(void *vm, const uint8_t *name, uint64_t name_len,
                                        uint32_t native_id, int32_t arity);
extern uint64_t espresso_format_value(void *vm, uint64_t val, uint8_t *dst, uint64_t cap);
extern uint64_t espresso_format_exception(void *vm, uint8_t *dst, uint64_t cap);
extern uint64_t espresso_make_string(void *vm, const uint8_t *ptr, uint64_t len);

/* ------------------------------------------------------------------------- */
/* Arena allocator with leak tracking (zero globals)                         */
/* ------------------------------------------------------------------------- */

typedef struct {
    uint64_t live;
    uint64_t allocs;
} arena_stats_t;

static void *test_alloc(void *ctx, uint64_t bytes) {
    arena_stats_t *st = (arena_stats_t *)ctx;
    void *p = calloc(1, bytes ? (size_t)bytes : 1);
    if (p && st) {
        st->live += bytes;
        st->allocs++;
    }
    return p;
}

static void test_free(void *ctx, void *ptr, uint64_t bytes) {
    arena_stats_t *st = (arena_stats_t *)ctx;
    if (ptr && st) {
        if (st->live >= bytes) st->live -= bytes;
        else st->live = 0;
    }
    free(ptr);
}

/* ------------------------------------------------------------------------- */
/* Host context & native DOM bridge (0x8000..0x8008, zero globals)           */
/* ------------------------------------------------------------------------- */

typedef struct {
    ht_doc_t *doc;
    ht_parser_t *parser;
    uint32_t doc_write_calls;
} dom_host_t;

static uint32_t arg_to_node_id(uint64_t v) {
    if ((v & ESP_TAG_MASK) == ESP_TAG_INT32) {
        return (uint32_t)(v & 0xFFFFFFFFULL);
    }
    return 0;
}

static void dom_set_element_text(ht_doc_t *doc, uint32_t id, const uint8_t *buf, uint32_t len) {
    ht_node_t *n = ht_dom_node(doc, id);
    if (!n) return;
    uint32_t kind = ht_dom_node_kind(n);
    if (kind == HT_NODE_TEXT || kind == HT_NODE_COMMENT || kind == HT_NODE_PI) {
        (void)ht_dom_set_text(doc, id, buf, len);
        return;
    }
    uint32_t c;
    while ((c = ht_dom_first_child_of(doc, id)) != 0) {
        (void)ht_dom_remove_child(doc, id, c);
    }
    if (len > 0) {
        uint32_t t = ht_dom_create_text(doc, buf, len);
        if (t != 0) {
            (void)ht_dom_append_child(doc, id, t);
        }
    }
}

static uint64_t host_native_dispatch(void *vm, const espresso_host_native_desc_t *desc) {
    dom_host_t *host = (dom_host_t *)(uintptr_t)espresso_get_host_ctx(vm);
    if (!host || !desc) return ESP_VAL_UNDEFINED;

    uint8_t buf0[4096];
    uint8_t buf1[4096];

    switch (desc->native_id) {
        case 0x8000u: { /* __ht_doc_write(html) */
            if (desc->argc >= 1) {
                uint64_t n = espresso_format_value(vm, desc->argv[0], buf0, sizeof buf0);
                (void)ht_tree_insert_input(host->parser, buf0, n);
                host->doc_write_calls++;
            }
            return ESP_VAL_UNDEFINED;
        }
        case 0x8001u: { /* __ht_get_by_id(id) */
            if (desc->argc < 1) return ESP_VAL_NULL;
            uint64_t n = espresso_format_value(vm, desc->argv[0], buf0, sizeof buf0);
            uint32_t id = ht_dom_get_element_by_id(host->doc, 0, buf0, n);
            return id ? (ESP_TAG_INT32 | (uint64_t)id) : ESP_VAL_NULL;
        }
        case 0x8002u: { /* __ht_set_attr(id, name, val) */
            if (desc->argc >= 3) {
                uint32_t id = arg_to_node_id(desc->argv[0]);
                uint64_t nlen = espresso_format_value(vm, desc->argv[1], buf0, sizeof buf0);
                uint64_t vlen = espresso_format_value(vm, desc->argv[2], buf1, sizeof buf1);
                uint32_t atom = ht_dom_intern_atom(host->doc, buf0, nlen);
                (void)ht_dom_set_attr(host->doc, id, atom, HT_NS_HTML, buf1, (uint32_t)vlen);
            }
            return ESP_VAL_UNDEFINED;
        }
        case 0x8003u: { /* __ht_get_attr(id, name) */
            if (desc->argc < 2) return ESP_VAL_NULL;
            uint32_t id = arg_to_node_id(desc->argv[0]);
            uint64_t nlen = espresso_format_value(vm, desc->argv[1], buf0, sizeof buf0);
            uint32_t atom = ht_dom_intern_atom(host->doc, buf0, nlen);
            ht_str_view_t v = ht_dom_get_attr(host->doc, id, atom, HT_NS_HTML);
            if (v.len == HT_ATTR_NOT_FOUND) return ESP_VAL_NULL;
            return espresso_make_string(vm, v.ptr, v.len);
        }
        case 0x8004u: { /* __ht_set_text(id, txt) */
            if (desc->argc >= 2) {
                uint32_t id = arg_to_node_id(desc->argv[0]);
                uint64_t tlen = espresso_format_value(vm, desc->argv[1], buf0, sizeof buf0);
                dom_set_element_text(host->doc, id, buf0, (uint32_t)tlen);
            }
            return ESP_VAL_UNDEFINED;
        }
        case 0x8005u: { /* __ht_get_text(id) */
            if (desc->argc < 1) return ESP_VAL_NULL;
            uint32_t id = arg_to_node_id(desc->argv[0]);
            uint64_t tlen = ht_dom_text_content(host->doc, id, buf0, sizeof buf0);
            if (tlen > sizeof buf0) tlen = sizeof buf0;
            return espresso_make_string(vm, buf0, tlen);
        }
        case 0x8006u: { /* __ht_set_inner_html(id, html) */
            if (desc->argc >= 2) {
                uint32_t id = arg_to_node_id(desc->argv[0]);
                uint64_t hlen = espresso_format_value(vm, desc->argv[1], buf0, sizeof buf0);
                (void)ht_dom_set_inner_html(host->doc, id, buf0, hlen, 1);
            }
            return ESP_VAL_UNDEFINED;
        }
        case 0x8007u: { /* __ht_has_class(id, cls) */
            if (desc->argc < 2) return ESP_VAL_FALSE;
            uint32_t id = arg_to_node_id(desc->argv[0]);
            uint64_t clen = espresso_format_value(vm, desc->argv[1], buf0, sizeof buf0);
            return ht_dom_has_class(host->doc, id, buf0, clen) ? ESP_VAL_TRUE : ESP_VAL_FALSE;
        }
        case 0x8008u: { /* __ht_shadow_root(id) */
            if (desc->argc < 1) return ESP_VAL_NULL;
            uint32_t id = arg_to_node_id(desc->argv[0]);
            uint32_t sr = ht_dom_shadow_root(host->doc, id);
            return sr ? (ESP_TAG_INT32 | (uint64_t)sr) : ESP_VAL_NULL;
        }
        default:
            return ESP_VAL_UNDEFINED;
    }
}

static int fail(const char *msg, int line) {
    fprintf(stderr, "test_espresso_dom FAIL line %d: %s\n", line, msg);
    return 1;
}
#define CHECK(cond, msg) do { if (!(cond)) return fail(msg, __LINE__); } while (0)

static int register_native_cstr(void *vm, const char *name, uint32_t nid, int32_t arity) {
    return espresso_register_native(vm, (const uint8_t *)name, (uint64_t)strlen(name), nid, arity);
}

static int eval_ok(void *vm, const uint8_t *src, uint64_t len, const char *label) {
    espresso_res_t res = espresso_eval(vm, src, len, 0, 0);
    if (res.status != 0) {
        uint8_t ebuf[512];
        uint64_t elen = espresso_format_exception(vm, ebuf, sizeof ebuf - 1);
        ebuf[elen] = 0;
        fprintf(stderr, "test_espresso_dom JS error (%s, status=%d): %s\n",
                label, res.status, (const char *)ebuf);
        return 1;
    }
    int32_t jst = espresso_run_jobs(vm);
    if (jst != 0) {
        fprintf(stderr, "test_espresso_dom JS job error (%s, status=%d)\n", label, jst);
        return 1;
    }
    return 0;
}

int main(void) {
    /* 1. Initialize Espresso VM with caller-owned 2 MiB heap */
    uint8_t vm[ESP_VM_SIZE];
    memset(vm, 0, sizeof vm);
    uint8_t *heap = (uint8_t *)calloc(1, ESP_HEAP_BYTES);
    CHECK(heap != NULL, "calloc espresso heap");
    CHECK(espresso_init(vm, heap, ESP_HEAP_BYTES) == 0, "espresso_init");

    /* 2. Initialize Hypertext DOM + streaming parser */
    arena_stats_t stats = {0, 0};
    ht_doc_t doc;
    ht_parser_t parser;
    CHECK(ht_dom_init(&doc, test_alloc, test_free, &stats) == 0, "ht_dom_init");
    CHECK(ht_tree_init(&parser, &doc, 1) == 0, "ht_tree_init");
    ht_tree_set_pause_on_script(&parser, 1);

    dom_host_t host;
    host.doc = &doc;
    host.parser = &parser;
    host.doc_write_calls = 0;

    espresso_set_host_ctx(vm, (uint64_t)(uintptr_t)&host);
    CHECK(espresso_get_host_ctx(vm) == (uint64_t)(uintptr_t)&host, "espresso_get_host_ctx");
    espresso_set_host_native_hook(vm, (uint64_t)(uintptr_t)host_native_dispatch);

    /* 3. Register host DOM natives (0x8000..0x8008) */
    CHECK(register_native_cstr(vm, "__ht_doc_write", 0x8000u, 1) == 0, "reg __ht_doc_write");
    CHECK(register_native_cstr(vm, "__ht_get_by_id", 0x8001u, 1) == 0, "reg __ht_get_by_id");
    CHECK(register_native_cstr(vm, "__ht_set_attr", 0x8002u, 3) == 0, "reg __ht_set_attr");
    CHECK(register_native_cstr(vm, "__ht_get_attr", 0x8003u, 2) == 0, "reg __ht_get_attr");
    CHECK(register_native_cstr(vm, "__ht_set_text", 0x8004u, 2) == 0, "reg __ht_set_text");
    CHECK(register_native_cstr(vm, "__ht_get_text", 0x8005u, 1) == 0, "reg __ht_get_text");
    CHECK(register_native_cstr(vm, "__ht_set_inner_html", 0x8006u, 2) == 0, "reg __ht_set_inner_html");
    CHECK(register_native_cstr(vm, "__ht_has_class", 0x8007u, 2) == 0, "reg __ht_has_class");
    CHECK(register_native_cstr(vm, "__ht_shadow_root", 0x8008u, 1) == 0, "reg __ht_shadow_root");

    /* 4. Bootstrap JS document wrapper */
    static const char bootstrap_js[] =
        "function _wrap(id) {\n"
        "  if (!id) return null;\n"
        "  return {\n"
        "    _id: id,\n"
        "    setAttribute: function(k, v) { __ht_set_attr(this._id, String(k), String(v)); },\n"
        "    getAttribute: function(k) { return __ht_get_attr(this._id, String(k)); },\n"
        "    get textContent() { return __ht_get_text(this._id); },\n"
        "    set textContent(v) { __ht_set_text(this._id, String(v)); },\n"
        "    set innerHTML(v) { __ht_set_inner_html(this._id, String(v)); },\n"
        "    classList: { contains: function(c) { return __ht_has_class(id, String(c)); } },\n"
        "    get shadowRoot() { return _wrap(__ht_shadow_root(this._id)); }\n"
        "  };\n"
        "}\n"
        "var document = {\n"
        "  write: function(s) { __ht_doc_write(String(s)); },\n"
        "  getElementById: function(id) { return _wrap(__ht_get_by_id(String(id))); }\n"
        "};\n";
    CHECK(eval_ok(vm, (const uint8_t *)bootstrap_js, sizeof(bootstrap_js) - 1, "bootstrap") == 0,
          "bootstrap JS failed");

    /* 5. Streaming parse with live <script> execution in Espresso */
    static const char html[] =
        "<!doctype html><html><head><title>Espresso+Hypertext</title></head><body>"
        "<div id=\"app\" class=\"panel featured\" data-state=\"init\">old</div>"
        "<div id=\"sh\"><template shadowrootmode=\"open\" shadowrootserializable><p>shadow-live</p></template></div>"
        "<div id=\"status\">pending</div>"
        "<script>"
        "document.write('<p id=\"dyn\">before</p><script>var d = document.getElementById(\"dyn\"); d.textContent = \"after-write\"; d.setAttribute(\"data-ok\", \"1\");<\\/script>');"
        "</script>"
        "<script>"
        "var app = document.getElementById(\"app\");"
        "app.innerHTML = \"<span><em>live</em></span>\";"
        "var tc = app.textContent;"
        "var hasFeat = app.classList.contains(\"featured\");"
        "var prev = app.getAttribute(\"data-state\");"
        "app.setAttribute(\"data-state\", prev + \":\" + tc + \":\" + (hasFeat ? \"yes\" : \"no\"));"
        "var shText = document.getElementById(\"sh\").shadowRoot.textContent;"
        "document.getElementById(\"status\").textContent = shText;"
        "</script>"
        "</body></html>";

    CHECK(ht_tree_feed(&parser, (const uint8_t *)html, sizeof(html) - 1) == 0, "ht_tree_feed");
    ht_tree_end(&parser);

    uint32_t script_runs = 0;
    uint32_t status = HT_PARSE_STATUS_NEED_MORE;
    uint8_t sbuf[4096];
    for (;;) {
        status = ht_tree_run(&parser);
        if (status == HT_PARSE_STATUS_SCRIPT) {
            uint32_t sn = ht_tree_script_node(&parser);
            CHECK(sn != 0, "script node non-zero");
            uint64_t slen = ht_dom_text_content(&doc, sn, sbuf, sizeof sbuf);
            CHECK(slen < sizeof sbuf, "script fits in buffer");
            CHECK(eval_ok(vm, sbuf, slen, "inline script") == 0, "inline script eval");
            script_runs++;
        } else {
            break;
        }
    }
    CHECK(status == HT_PARSE_STATUS_DONE, "parser finished");
    CHECK(script_runs == 3, "expected 3 script executions (2 inline + 1 nested document.write)");
    CHECK(host.doc_write_calls == 1, "expected 1 document.write call");

    /* 6. Verify final serialized HTML including Declarative Shadow DOM */
    uint8_t out[4096];
    uint64_t out_len = ht_serialize_html_shadow(&doc, 0, out, sizeof out - 1, 1, 1);
    CHECK(out_len < sizeof out - 1, "serialized output fits");
    out[out_len] = 0;

    static const char expected[] =
        "<!DOCTYPE html><html><head><title>Espresso+Hypertext</title></head><body>"
        "<div id=\"app\" class=\"panel featured\" data-state=\"init:live:yes\"><span><em>live</em></span></div>"
        "<div id=\"sh\"><template shadowrootmode=\"open\" shadowrootserializable=\"\"><p>shadow-live</p></template></div>"
        "<div id=\"status\">shadow-live</div>"
        "<script>"
        "document.write('<p id=\"dyn\">before</p><script>var d = document.getElementById(\"dyn\"); d.textContent = \"after-write\"; d.setAttribute(\"data-ok\", \"1\");<\\/script>');"
        "</script>"
        "<p id=\"dyn\" data-ok=\"1\">after-write</p>"
        "<script>var d = document.getElementById(\"dyn\"); d.textContent = \"after-write\"; d.setAttribute(\"data-ok\", \"1\");</script>"
        "<script>"
        "var app = document.getElementById(\"app\");"
        "app.innerHTML = \"<span><em>live</em></span>\";"
        "var tc = app.textContent;"
        "var hasFeat = app.classList.contains(\"featured\");"
        "var prev = app.getAttribute(\"data-state\");"
        "app.setAttribute(\"data-state\", prev + \":\" + tc + \":\" + (hasFeat ? \"yes\" : \"no\"));"
        "var shText = document.getElementById(\"sh\").shadowRoot.textContent;"
        "document.getElementById(\"status\").textContent = shText;"
        "</script>"
        "</body></html>";

    if (out_len != sizeof(expected) - 1 || memcmp(out, expected, sizeof(expected) - 1) != 0) {
        fprintf(stderr, "test_espresso_dom FAIL: serialized HTML mismatch\n");
        fprintf(stderr, "  GOT (%llu): %s\n", (unsigned long long)out_len, (const char *)out);
        fprintf(stderr, "  EXP (%zu): %s\n", sizeof(expected) - 1, expected);
        return 1;
    }

    /* 7. Clean up and verify zero leaks */
    ht_tree_destroy(&parser);
    ht_dom_destroy(&doc);
    CHECK(stats.live == 0, "hypertext zero leaked bytes");
    espresso_destroy(vm);
    free(heap);

    printf("test_espresso_dom OK (scripts=%u, doc_writes=%u, serialized=%llu bytes, live=%llu)\n",
           script_runs, host.doc_write_calls,
           (unsigned long long)out_len, (unsigned long long)stats.live);
    return 0;
}

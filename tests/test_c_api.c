/* tests/test_c_api.c — Public C ABI conformance test (static .a + shared .so + a64) */
#include "hypertext.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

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

static int fail(const char *msg, int line) {
    fprintf(stderr, "test_c_api FAIL line %d: %s\n", line, msg);
    return 1;
}
#define CHECK(cond, msg) do { if (!(cond)) return fail(msg, __LINE__); } while (0)

static int eq_bytes(const char *got, uint64_t got_len, const char *exp) {
    size_t n = strlen(exp);
    return got_len == n && memcmp(got, exp, n) == 0;
}

static int check_decode(ht_doc_t *doc, uint32_t enc, const uint8_t *src, uint64_t len,
                        const char *exp, int line) {
    ht_decoded_input_t di;
    memset(&di, 0, sizeof di);
    if (ht_decode_to_doc(doc, src, len, enc, &di) != 0) return fail("decode_to_doc failed", line);
    if (!eq_bytes((const char *)di.ptr, di.len, exp)) {
        ht_free_decoded(doc, &di);
        return fail("decoded output mismatch", line);
    }
    ht_free_decoded(doc, &di);
    return 0;
}
#define CHECK_DECODE(enc, arr, exp) do { \
    if (check_decode(&doc, enc, arr, sizeof arr, exp, __LINE__)) return 1; \
} while (0)

typedef struct {
    char buf[4096];
    uint64_t len;
    uint64_t calls;
} cb_sink_t;

static uint64_t test_write_cb(void *ctx, const uint8_t *ptr, uint64_t len) {
    cb_sink_t *s = (cb_sink_t *)ctx;
    s->calls++;
    if (s->len + len < sizeof s->buf) {
        memcpy(s->buf + s->len, ptr, (size_t)len);
    }
    s->len += len;
    return 0;
}

typedef struct {
    uint32_t inserts;
    uint32_t removes;
    uint32_t attrs;
    uint32_t texts;
    uint32_t last_node;
} mut_log_t;

static void test_mut_cb(void *ctx, uint32_t event_kind, uint32_t node_id) {
    mut_log_t *m = (mut_log_t *)ctx;
    m->last_node = node_id;
    if (event_kind == HT_MUT_INSERT) m->inserts++;
    else if (event_kind == HT_MUT_REMOVE) m->removes++;
    else if (event_kind == HT_MUT_ATTR) m->attrs++;
    else if (event_kind == HT_MUT_TEXT) m->texts++;
}

typedef struct {
    uint32_t codes[128];
    uint64_t offsets[128];
    uint32_t count;
} err_log_t;

static void test_err_cb(void *ctx, uint32_t err_code, uint64_t byte_offset) {
    err_log_t *e = (err_log_t *)ctx;
    if (e->count < 128) {
        e->codes[e->count] = err_code;
        e->offsets[e->count] = byte_offset;
    }
    e->count++;
}

static int has_error(const err_log_t *e, uint32_t code, uint64_t *offset_out) {
    uint32_t i;
    for (i = 0; i < e->count && i < 128; i++) {
        if (e->codes[i] == code) {
            if (offset_out) *offset_out = e->offsets[i];
            return 1;
        }
    }
    return 0;
}

static void tok_scan_errors(ht_doc_t *doc, const char *src, err_log_t *log) {
    ht_tok_t tok;
    ht_token_t token;
    memset(log, 0, sizeof *log);
    memset(&tok, 0, sizeof tok);
    if (ht_tok_init(&tok, doc) != 0) return;
    ht_tok_set_error_cb(&tok, test_err_cb, log);
    (void)ht_tok_feed(&tok, (const uint8_t *)src, strlen(src));
    ht_tok_end(&tok);
    while (ht_tok_next(&tok, &token) == HT_TOK_STATUS_TOKEN) {}
    ht_tok_destroy(&tok);
}

static uint32_t tree_scan(ht_doc_t *doc, const char *src, err_log_t *log,
                          int set_enc, uint32_t enc, uint32_t tentative,
                          uint32_t *detected_out) {
    ht_parser_t parser;
    uint32_t st;
    memset(log, 0, sizeof *log);
    memset(&parser, 0, sizeof parser);
    if (ht_tree_init(&parser, doc, 1) != 0) return 99u;
    ht_tree_set_error_cb(&parser, test_err_cb, log);
    if (set_enc) ht_tree_set_encoding(&parser, enc, tentative);
    (void)ht_tree_feed(&parser, (const uint8_t *)src, strlen(src));
    ht_tree_end(&parser);
    do { st = ht_tree_run(&parser); } while (st == HT_PARSE_STATUS_NEED_MORE);
    if (detected_out) *detected_out = ht_tree_detected_encoding(&parser);
    ht_tree_destroy(&parser);
    return st;
}

int main(void) {
    CHECK(sizeof(ht_node_t) == 32, "sizeof ht_node_t");
    CHECK(sizeof(ht_attr_t) == 16, "sizeof ht_attr_t");
    CHECK(sizeof(ht_token_t) == 88, "sizeof ht_token_t");
    CHECK(sizeof(ht_doc_t) == 168, "sizeof ht_doc_t");
    CHECK(sizeof(ht_tok_t) == 488, "sizeof ht_tok_t");
    CHECK(sizeof(ht_parser_t) == 736, "sizeof ht_parser_t");

    ht_doc_t doc;
    memset(&doc, 0, sizeof doc);
    arena_stats_t stats = {0, 0};
    CHECK(ht_dom_init(&doc, test_alloc, test_free, &stats) == 0, "dom_init");
    CHECK(stats.live > 0, "dom_init allocates root");

    /* Markup parse + DOM inspection + serialization roundtrip */
    const char *html =
        "<!doctype html><p id=\"x\" data-a=\"1&amp;2\">Hi &lt;3 &nbsp;<br>"
        "<img alt='a\"b'><template><b>t</b></template>";
    uint8_t out[4096];
    uint32_t root = ht_parse_html(&doc, (const uint8_t *)html, strlen(html), 0, 1);
    CHECK(root != 0, "ht_parse_html root");
    ht_node_t *root_n = ht_dom_node(&doc, root);
    CHECK(root_n != NULL, "root node");
    CHECK(ht_dom_node_kind(root_n) == HT_NODE_ELEMENT, "root element");
    CHECK(ht_dom_node_ns(root_n) == HT_NS_HTML, "root ns html");

    uint32_t p_atom = ht_dom_intern_atom(&doc, (const uint8_t *)"p", 1);
    CHECK(p_atom != 0, "intern p");
    uint32_t p_id = ht_dom_find_element(&doc, root, HT_NS_HTML, p_atom);
    CHECK(p_id != 0, "find p");
    ht_node_t *pn = ht_dom_node(&doc, p_id);
    CHECK(ht_dom_node_attr_count(pn) == 2, "p attr count");
    ht_attr_t *a0 = ht_dom_attr_at(&doc, p_id, 0);
    ht_atom_view_t an0 = ht_dom_atom_str(&doc, a0->name_atom);
    CHECK(an0.len == 2 && memcmp(an0.ptr, "id", 2) == 0, "attr0 name");
    CHECK(a0->val_len == 1 && ht_dom_str_ptr(&doc, a0->val_off)[0] == 'x', "attr0 value");

    uint64_t slen = ht_serialize_html(&doc, 0, out, sizeof out - 1, 1);
    CHECK(slen < sizeof out, "serialize len");
    out[slen] = 0;
    const char *expect_html =
        "<!DOCTYPE html><html><head></head><body><p id=\"x\" data-a=\"1&amp;2\">"
        "Hi &lt;3 &nbsp;<br><img alt=\"a&quot;b\"><template><b>t</b></template></p></body></html>";
    CHECK(eq_bytes((const char *)out, slen, expect_html), "serialized html");

    uint64_t tlen = ht_dump_tree(&doc, 0, out, sizeof out - 1);
    CHECK(tlen < sizeof out, "dump_tree len");
    out[tlen] = 0;
    const char *expect_tree =
        "#document\n"
        "| <!DOCTYPE html>\n"
        "| <html>\n"
        "|   <head>\n"
        "|   <body>\n"
        "|     <p>\n"
        "|       data-a=\"1&2\"\n"
        "|       id=\"x\"\n"
        "|       \"Hi <3 \xC2\xA0\"\n"
        "|       <br>\n"
        "|       <img>\n"
        "|         alt=\"a\"b\"\n"
        "|       <template>\n"
        "|         content\n"
        "|           <b>\n"
        "|             \"t\"\n";
    CHECK(eq_bytes((const char *)out, tlen, expect_tree), "dump_tree output");

    /* Buffer-too-small returns required length */
    uint8_t tiny[8];
    memset(tiny, 0xAA, sizeof tiny);
    uint64_t req = ht_serialize_html(&doc, 0, tiny, 8, 1);
    CHECK(req == slen, "serialize required length");
    CHECK(tiny[0] == '<', "serialize writes prefix when truncated");

    ht_dom_reset(&doc);
    CHECK(stats.live == 0, "dom_reset frees all allocations");

    /* Reuse doc: fragment parse + fragment serialization + streaming tree */
    memset(&doc, 0, sizeof doc);
    CHECK(ht_dom_init(&doc, test_alloc, test_free, &stats) == 0, "dom_init reuse");
    uint32_t div = ht_dom_intern_atom(&doc, (const uint8_t *)"div", 3);
    const char *frag = "<b>bold</b> &amp; text";
    uint32_t froot = ht_parse_fragment_utf8(&doc, HT_NS_HTML, div,
                                            (const uint8_t *)frag, strlen(frag), 1);
    CHECK(froot != 0, "fragment root");
    uint64_t flen = ht_serialize_fragment(&doc, froot, out, sizeof out - 1, 1);
    CHECK(flen < sizeof out, "fragment serialize len");
    out[flen] = 0;
    CHECK(eq_bytes((const char *)out, flen, "<b>bold</b> &amp; text"), "fragment html");

    /* Streaming parser in two chunks */
    ht_parser_t parser;
    memset(&parser, 0, sizeof parser);
    CHECK(ht_tree_init(&parser, &doc, 1) == 0, "tree_init");
    const char *part1 = "<sec";
    const char *part2 = "tion id=z>chunk</section>";
    CHECK(ht_tree_feed(&parser, (const uint8_t *)part1, strlen(part1)) == 0, "tree_feed1");
    CHECK(ht_tree_feed(&parser, (const uint8_t *)part2, strlen(part2)) == 0, "tree_feed2");
    ht_tree_end(&parser);
    uint32_t st;
    do { st = ht_tree_run(&parser); } while (st == HT_PARSE_STATUS_NEED_MORE);
    CHECK(st == HT_PARSE_STATUS_DONE, "tree_run done");
    uint32_t sroot = ht_tree_root(&parser);
    CHECK(sroot != 0, "tree_root");
    uint32_t sec_atom = ht_dom_intern_atom(&doc, (const uint8_t *)"section", 7);
    uint32_t sec = ht_dom_find_element(&doc, sroot, HT_NS_HTML, sec_atom);
    CHECK(sec != 0, "find streamed section");
    ht_tree_destroy(&parser);

    /* Streaming tokenizer */
    ht_tok_t tok;
    ht_token_t token;
    memset(&tok, 0, sizeof tok);
    CHECK(ht_tok_init(&tok, &doc) == 0, "tok_init");
    const char *tsrc = "<p a=1>hi</p><!--c--><?pi d?>";
    CHECK(ht_tok_feed(&tok, (const uint8_t *)tsrc, strlen(tsrc)) == 0, "tok_feed");
    ht_tok_end(&tok);
    int seen_start = 0, seen_text = 0, seen_comment = 0, seen_pi = 0, seen_eof = 0;
    for (;;) {
        uint32_t r = ht_tok_next(&tok, &token);
        CHECK(r == HT_TOK_STATUS_TOKEN, "tok_next");
        if (token.kind == HT_TOK_START_TAG) {
            seen_start++;
            CHECK(token.name_atom == ht_dom_intern_atom(&doc, (const uint8_t *)"p", 1), "tok tag p");
            CHECK(token.attrs_count == 1, "tok attr count");
        } else if (token.kind == HT_TOK_CHARACTER) {
            seen_text++;
        } else if (token.kind == HT_TOK_COMMENT) {
            seen_comment++;
        } else if (token.kind == HT_TOK_PROCESSING_INSTRUCTION) {
            seen_pi++;
        } else if (token.kind == HT_TOK_EOF) {
            seen_eof = 1;
            break;
        }
    }
    CHECK(seen_start == 1 && seen_text == 1 && seen_comment == 1 && seen_pi == 1 && seen_eof == 1,
          "tokenizer token counts");
    ht_tok_destroy(&tok);

    ht_dom_reset(&doc);
    CHECK(stats.live == 0, "dom_reset after streaming frees all");

    /* Encoding decode path: meta charset windows-1252 0x80 -> Euro sign UTF-8 */
    memset(&doc, 0, sizeof doc);
    CHECK(ht_dom_init(&doc, test_alloc, test_free, &stats) == 0, "dom_init enc");
    const uint8_t encsrc[] = "<meta charset=windows-1252>\x80";
    ht_decoded_input_t di;
    memset(&di, 0, sizeof di);
    CHECK(ht_decode_to_doc(&doc, encsrc, sizeof encsrc - 1, 0, &di) == 0, "decode_to_doc");
    CHECK(di.encoding == HT_ENC_WINDOWS_1252, "detected windows-1252");
    CHECK(di.len >= 3 && memcmp(di.ptr + di.len - 3, "\xE2\x82\xAC", 3) == 0, "decoded euro utf8");
    ht_free_decoded(&doc, &di);
    ht_dom_reset(&doc);
    CHECK(stats.live == 0, "dom_reset after decode frees all");

    /* M6 regressions: safe NULL guards, doc.reset direct reuse, replacement encoding,
     * PI NUL->FFFD, selectedcontent >32 children / last-selected / disabled optgroup /
     * select size>1 / template sync, UTF-16 attr sort, DocFrag expansion & leaf parent guard. */
    /* 1. Direct reuse after ht_dom_reset (without calling ht_dom_init again) + NULL guards */
    CHECK(ht_dom_str_ptr(&doc, 0) == NULL, "str_ptr(0) safe before any str page");
    const char *reuse_html = "<p>ok</p>";
    uint32_t reuse_root = ht_parse_utf8(&doc, (const uint8_t *)reuse_html, strlen(reuse_html), 1);
    CHECK(reuse_root != 0, "parse_utf8 directly after dom_reset");
    CHECK(ht_dom_doctype_extra(&doc, reuse_root) == NULL, "doctype_extra rejects non-doctype");
    uint64_t rlen = ht_serialize_html(&doc, 0, out, sizeof out - 1, 1);
    out[rlen] = 0;
    CHECK(eq_bytes((const char *)out, rlen, "<html><head></head><body><p>ok</p></body></html>"),
          "serialize directly after dom_reset");
    ht_dom_reset(&doc);
    CHECK(stats.live == 0, "live == 0 after reuse reset");

    /* 2. WHATWG replacement encoding: non-empty input -> single U+FFFD */
    const char *rep_src = "<script>alert(1)</script>";
    memset(&di, 0, sizeof di);
    CHECK(ht_decode_to_doc(&doc, (const uint8_t *)rep_src, strlen(rep_src), HT_ENC_REPLACEMENT, &di) == 0,
          "decode replacement");
    CHECK(di.len == 3 && memcmp(di.ptr, "\xEF\xBF\xBD", 3) == 0, "replacement emits single U+FFFD");
    ht_free_decoded(&doc, &di);
    memset(&di, 0, sizeof di);
    CHECK(ht_decode_to_doc(&doc, (const uint8_t *)"", 0, HT_ENC_REPLACEMENT, &di) == 0,
          "decode empty replacement");
    CHECK(di.len == 0, "empty replacement emits 0 bytes");
    ht_free_decoded(&doc, &di);
    ht_dom_reset(&doc);

    /* 3. PI data state replaces NUL with U+FFFD */
    const uint8_t pi_nul[] = { '<', '?', 'f', 'o', 'o', ' ', 'a', 0x00, 'b', '?', '>' };
    CHECK(ht_parse_utf8(&doc, pi_nul, sizeof pi_nul, 1) != 0, "parse PI with NUL");
    rlen = ht_dump_tree(&doc, 0, out, sizeof out - 1);
    out[rlen] = 0;
    CHECK(strstr((const char *)out, "<?foo a\xEF\xBF\xBD" "b?>") != NULL, "PI NUL replaced with U+FFFD");
    ht_dom_reset(&doc);

    /* 4. selectedcontent: >32 direct children in <option> (no heap overflow!) */
    {
        char big_sel[2048];
        size_t pos = 0;
        pos += (size_t)snprintf(big_sel + pos, sizeof big_sel - pos,
                                "<select><button><selectedcontent></button><option>");
        for (int i = 0; i < 40; i++) {
            pos += (size_t)snprintf(big_sel + pos, sizeof big_sel - pos, "<b>%d</b>", i);
        }
        pos += (size_t)snprintf(big_sel + pos, sizeof big_sel - pos, "</option></select>");
        CHECK(ht_parse_utf8(&doc, (const uint8_t *)big_sel, pos, 1) != 0, "parse 40-child option");
        rlen = ht_serialize_html(&doc, 0, out, sizeof out - 1, 1);
        out[rlen] = 0;
        CHECK(strstr((const char *)out, "<selectedcontent><b>0</b>") != NULL &&
              strstr((const char *)out, "<b>39</b></selectedcontent>") != NULL,
              "selectedcontent cloned all 40 direct children");
        ht_dom_reset(&doc);
    }

    /* 5. selectedcontent: last <option selected> wins, disabled <optgroup> skipped, size=2 empty, <template> synced */
    {
        const char *s_last = "<select><button><selectedcontent></button><option selected>A<option selected>B</select>";
        CHECK(ht_parse_utf8(&doc, (const uint8_t *)s_last, strlen(s_last), 1) != 0, "parse last selected");
        rlen = ht_serialize_html(&doc, 0, out, sizeof out - 1, 1);
        out[rlen] = 0;
        CHECK(strstr((const char *)out, "<selectedcontent>B</selectedcontent>") != NULL, "last selected wins");
        ht_dom_reset(&doc);

        const char *s_optg = "<select><button><selectedcontent></button><optgroup disabled><option>A</optgroup><option>B</select>";
        CHECK(ht_parse_utf8(&doc, (const uint8_t *)s_optg, strlen(s_optg), 1) != 0, "parse disabled optgroup");
        rlen = ht_serialize_html(&doc, 0, out, sizeof out - 1, 1);
        out[rlen] = 0;
        CHECK(strstr((const char *)out, "<selectedcontent>B</selectedcontent>") != NULL, "disabled optgroup skipped");
        ht_dom_reset(&doc);

        const char *s_size = "<select size=2><button><selectedcontent></button><option>A</select>";
        CHECK(ht_parse_utf8(&doc, (const uint8_t *)s_size, strlen(s_size), 1) != 0, "parse select size=2");
        rlen = ht_serialize_html(&doc, 0, out, sizeof out - 1, 1);
        out[rlen] = 0;
        CHECK(strstr((const char *)out, "<selectedcontent></selectedcontent>") != NULL, "size=2 leaves selectedcontent empty");
        ht_dom_reset(&doc);

        const char *s_tmpl = "<template><select><button><selectedcontent></button><option>T</select></template>";
        CHECK(ht_parse_utf8(&doc, (const uint8_t *)s_tmpl, strlen(s_tmpl), 1) != 0, "parse select in template");
        rlen = ht_serialize_html(&doc, 0, out, sizeof out - 1, 1);
        out[rlen] = 0;
        CHECK(strstr((const char *)out, "<selectedcontent>T</selectedcontent>") != NULL, "selectedcontent synced inside template");
        ht_dom_reset(&doc);
    }

    /* 6. WPT dump UTF-16 code-unit attr sort: U+10000 (0xD800) sorts before U+FFFD (0xFFFD) */
    {
        const uint8_t u16_html[] = "<div \xEF\xBF\xBD=1 \xF0\x90\x80\x80=2></div>";
        CHECK(ht_parse_utf8(&doc, u16_html, sizeof u16_html - 1, 1) != 0, "parse utf16 sort html");
        rlen = ht_dump_tree(&doc, 0, out, sizeof out - 1);
        out[rlen] = 0;
        const char *p1 = strstr((const char *)out, "\xF0\x90\x80\x80=\"2\"");
        const char *p2 = strstr((const char *)out, "\xEF\xBF\xBD=\"1\"");
        CHECK(p1 != NULL && p2 != NULL && p1 < p2, "UTF-16 attr sort puts U+10000 before U+FFFD");
        ht_dom_reset(&doc);
    }

    /* 7. DOM append_child rejects leaf parent and expands DocumentFragment children */
    {
        CHECK(ht_dom_init(&doc, test_alloc, test_free, &stats) == 0, "dom_init mut");
        uint32_t d_atom = ht_dom_intern_atom(&doc, (const uint8_t *)"div", 3);
        uint32_t div_el = ht_dom_create_element(&doc, HT_NS_HTML, d_atom);
        uint32_t t1 = ht_dom_create_text(&doc, (const uint8_t *)"a", 1);
        uint32_t t2 = ht_dom_create_text(&doc, (const uint8_t *)"b", 1);
        CHECK(ht_dom_append_child(&doc, t1, t2) == 0, "append_child rejects text parent");
        uint32_t frag_id = ht_dom_create_docfrag(&doc);
        CHECK(ht_dom_append_child(&doc, frag_id, t1) != 0, "frag append t1");
        CHECK(ht_dom_append_child(&doc, frag_id, t2) != 0, "frag append t2");
        CHECK(ht_dom_append_child(&doc, div_el, frag_id) != 0, "div append frag");
        CHECK(ht_dom_first_child_of(&doc, frag_id) == 0, "frag emptied");
        CHECK(ht_dom_first_child_of(&doc, div_el) == t1, "div first child is t1");
        CHECK(ht_dom_next_sibling_of(&doc, t1) == t2, "t1 next sibling is t2");
        ht_dom_reset(&doc);
        CHECK(stats.live == 0, "dom_reset frees all after M6 regressions");
    }

    /* 8. Extended C ABI: doc accessors, get_attr, node_text, mutation hooks,
     * encoding lookup/name/sniff, streaming serializer callbacks, dom_destroy */
    {
        CHECK(sizeof(ht_mutation_hooks_t) == 16, "sizeof ht_mutation_hooks_t");
        CHECK(sizeof(ht_sniff_result_t) == 16, "sizeof ht_sniff_result_t");

        /* Quirks mode: no doctype -> HT_QUIRKS_FULL */
        const char *quirky = "<p>q</p>";
        CHECK(ht_parse_utf8(&doc, (const uint8_t *)quirky, strlen(quirky), 1) != 0, "parse quirky");
        CHECK(ht_dom_root(&doc) != 0, "dom_root non-zero");
        CHECK(ht_dom_doctype(&doc) == 0, "dom_doctype == 0 without doctype");
        CHECK(ht_dom_quirks_mode(&doc) == HT_QUIRKS_FULL, "quirks mode full");
        CHECK(ht_dom_node_count(&doc) >= 5, "node_count >= 5");
        ht_dom_destroy(&doc);
        CHECK(stats.live == 0, "dom_destroy frees all");
        CHECK(ht_dom_root(&doc) == 0 && ht_dom_node_count(&doc) == 0, "after destroy root/count 0");

        /* Standards mode: doctype + attrs + text/comment/PI + callback serializers */
        const char *std_html =
            "<!doctype html><div id=\"main\" data-empty=\"\">hello<!--cmt--><?pi body?></div>";
        uint32_t sroot = ht_parse_utf8(&doc, (const uint8_t *)std_html, strlen(std_html), 1);
        CHECK(sroot != 0, "parse std_html");
        CHECK(ht_dom_root(&doc) != 0, "dom_root set");
        CHECK(ht_dom_doctype(&doc) != 0, "dom_doctype set");
        CHECK(ht_dom_quirks_mode(&doc) == HT_QUIRKS_NONE, "quirks mode none");
        CHECK(ht_dom_node_count(&doc) >= 8, "std_html node_count");

        uint32_t div_atom = ht_dom_intern_atom(&doc, (const uint8_t *)"div", 3);
        uint32_t id_atom = ht_dom_intern_atom(&doc, (const uint8_t *)"id", 2);
        uint32_t empty_atom = ht_dom_intern_atom(&doc, (const uint8_t *)"data-empty", 10);
        uint32_t miss_atom = ht_dom_intern_atom(&doc, (const uint8_t *)"missing", 7);
        uint32_t div_id = ht_dom_find_element(&doc, sroot, HT_NS_HTML, div_atom);
        CHECK(div_id != 0, "find div");

        /* ht_dom_get_attr: hit, empty, miss */
        ht_str_view_t av_hit = ht_dom_get_attr(&doc, div_id, id_atom, HT_NS_HTML);
        CHECK(av_hit.len == 4 && memcmp(av_hit.ptr, "main", 4) == 0, "get_attr hit");
        ht_str_view_t av_empty = ht_dom_get_attr(&doc, div_id, empty_atom, HT_NS_HTML);
        CHECK(av_empty.len == 0, "get_attr empty value");
        ht_str_view_t av_miss = ht_dom_get_attr(&doc, div_id, miss_atom, HT_NS_HTML);
        CHECK(av_miss.len == HT_ATTR_NOT_FOUND && av_miss.ptr == NULL, "get_attr miss");

        /* ht_dom_node_text: text, comment, PI, and non-text element */
        ht_str_view_t el_txt = ht_dom_node_text(&doc, div_id);
        CHECK(el_txt.ptr == NULL && el_txt.len == 0, "node_text on element is empty");
        uint32_t c1 = ht_dom_first_child_of(&doc, div_id);
        uint32_t c2 = ht_dom_next_sibling_of(&doc, c1);
        uint32_t c3 = ht_dom_next_sibling_of(&doc, c2);
        ht_str_view_t t1v = ht_dom_node_text(&doc, c1);
        CHECK(t1v.len == 5 && memcmp(t1v.ptr, "hello", 5) == 0, "node_text on text");
        ht_str_view_t t2v = ht_dom_node_text(&doc, c2);
        CHECK(t2v.len == 3 && memcmp(t2v.ptr, "cmt", 3) == 0, "node_text on comment");
        ht_str_view_t t3v = ht_dom_node_text(&doc, c3);
        CHECK(t3v.len == 4 && memcmp(t3v.ptr, "body", 4) == 0, "node_text on PI");

        /* Callback serializers match buffer serializers */
        cb_sink_t sink;
        memset(&sink, 0, sizeof sink);
        uint64_t cb_hlen = ht_serialize_html_cb(&doc, 0, test_write_cb, &sink, 1);
        uint64_t buf_hlen = ht_serialize_html(&doc, 0, out, sizeof out - 1, 1);
        CHECK(cb_hlen == buf_hlen && sink.len == buf_hlen && sink.calls > 0, "serialize_html_cb len");
        CHECK(memcmp(sink.buf, out, (size_t)buf_hlen) == 0, "serialize_html_cb matches buffer");

        memset(&sink, 0, sizeof sink);
        uint64_t cb_flen = ht_serialize_fragment_cb(&doc, div_id, test_write_cb, &sink, 1);
        uint64_t buf_flen = ht_serialize_fragment(&doc, div_id, out, sizeof out - 1, 1);
        CHECK(cb_flen == buf_flen && sink.len == buf_flen, "serialize_fragment_cb len");
        CHECK(memcmp(sink.buf, out, (size_t)buf_flen) == 0, "serialize_fragment_cb matches buffer");

        memset(&sink, 0, sizeof sink);
        uint64_t cb_tlen = ht_dump_tree_cb(&doc, 0, test_write_cb, &sink);
        uint64_t buf_tlen = ht_dump_tree(&doc, 0, out, sizeof out - 1);
        CHECK(cb_tlen == buf_tlen && sink.len == buf_tlen, "dump_tree_cb len");
        CHECK(memcmp(sink.buf, out, (size_t)buf_tlen) == 0, "dump_tree_cb matches buffer");

        /* Mutation hooks */
        mut_log_t mlog;
        memset(&mlog, 0, sizeof mlog);
        ht_mutation_hooks_t mhooks = { test_mut_cb, &mlog };
        ht_dom_set_mutation_hooks(&doc, &mhooks);
        uint32_t span_atom = ht_dom_intern_atom(&doc, (const uint8_t *)"span", 4);
        uint32_t span_id = ht_dom_create_element(&doc, HT_NS_HTML, span_atom);
        CHECK(ht_dom_append_child(&doc, div_id, span_id) != 0, "mut append_child");
        CHECK(mlog.inserts == 1 && mlog.last_node == span_id, "mut insert fired");
        CHECK(ht_dom_set_attr(&doc, span_id, id_atom, HT_NS_HTML, (const uint8_t *)"s", 1) != 0, "mut set_attr");
        CHECK(mlog.attrs == 1 && mlog.last_node == span_id, "mut attr fired");
        CHECK(ht_dom_remove_child(&doc, div_id, span_id) != 0, "mut remove_child");
        CHECK(mlog.removes == 1 && mlog.last_node == span_id, "mut remove fired");
        ht_dom_set_mutation_hooks(&doc, NULL);

        /* Encoding lookup, name, and sniff */
        CHECK(ht_enc_lookup((const uint8_t *)"UTF-8", 5) == HT_ENC_UTF8, "enc_lookup utf-8");
        CHECK(ht_enc_lookup((const uint8_t *)"  latin1 ", 9) == HT_ENC_WINDOWS_1252, "enc_lookup latin1");
        CHECK(ht_enc_lookup((const uint8_t *)"nope-enc", 8) == HT_ENC_NONE, "enc_lookup unknown");

        ht_str_view_t en_u8 = ht_enc_name(HT_ENC_UTF8);
        CHECK(en_u8.len == 5 && memcmp(en_u8.ptr, "UTF-8", 5) == 0, "enc_name UTF-8");
        ht_str_view_t en_w = ht_enc_name(HT_ENC_WINDOWS_1252);
        CHECK(en_w.len == 12 && memcmp(en_w.ptr, "windows-1252", 12) == 0, "enc_name windows-1252");
        ht_str_view_t en_bad = ht_enc_name(999);
        CHECK(en_bad.len == 0, "enc_name unknown");

        const uint8_t bom_u8[] = { 0xEF, 0xBB, 0xBF, '<', 'p', '>' };
        ht_sniff_result_t sr1 = ht_enc_sniff(&doc, bom_u8, sizeof bom_u8, 0);
        CHECK(sr1.encoding == HT_ENC_UTF8 && sr1.bom_len == 3, "enc_sniff utf-8 BOM");

        const uint8_t bom_u16le[] = { 0xFF, 0xFE, '<', 0x00 };
        ht_sniff_result_t sr2 = ht_enc_sniff(&doc, bom_u16le, sizeof bom_u16le, 0);
        CHECK(sr2.encoding == HT_ENC_UTF16LE && sr2.bom_len == 2, "enc_sniff utf-16le BOM");

        const uint8_t meta_koi[] = "<meta charset=koi8-r><p>x</p>";
        ht_sniff_result_t sr3 = ht_enc_sniff(&doc, meta_koi, sizeof meta_koi - 1, 0);
        CHECK(sr3.encoding == HT_ENC_KOI8_R && sr3.bom_len == 0, "enc_sniff meta koi8-r");

        ht_sniff_result_t sr4 = ht_enc_sniff(&doc, meta_koi, sizeof meta_koi - 1, HT_ENC_UTF8);
        CHECK(sr4.encoding == HT_ENC_UTF8 && sr4.bom_len == 0, "enc_sniff transport override");

        ht_dom_destroy(&doc);
        CHECK(stats.live == 0, "dom_destroy frees all after extended C ABI tests");
    }

    /* 9. M11b: WPT scripted_*.dat conformance (all 6 cases across 4 files) */
    {
        /* 9a. scripted_adoption01.dat */
        {
            const char *src =
                "<p><b id=\"A\"><script>document.getElementById(\"A\").id = \"B\"</script></p>TEXT</b>";
            ht_parser_t p;
            memset(&p, 0, sizeof p);
            CHECK(ht_dom_init(&doc, test_alloc, test_free, &stats) == 0, "m11b_adopt dom_init");
            CHECK(ht_tree_init(&p, &doc, 1) == 0, "m11b_adopt tree_init");
            ht_tree_set_pause_on_script(&p, 1);
            CHECK(ht_tree_feed(&p, (const uint8_t *)src, strlen(src)) == 0, "m11b_adopt feed");
            ht_tree_end(&p);
            int pauses = 0;
            uint32_t s;
            while ((s = ht_tree_run(&p)) == HT_PARSE_STATUS_SCRIPT) {
                pauses++;
                uint32_t sc = ht_tree_script_node(&p);
                CHECK(sc != 0, "m11b_adopt script node");
                uint32_t b_el = ht_dom_parent_of(&doc, sc);
                uint32_t id_atom = ht_dom_intern_atom(&doc, (const uint8_t *)"id", 2);
                CHECK(ht_dom_set_attr(&doc, b_el, id_atom, HT_NS_HTML, (const uint8_t *)"B", 1) != 0,
                      "m11b_adopt set id=B");
            }
            CHECK(s == HT_PARSE_STATUS_DONE && pauses == 1, "m11b_adopt done");
            uint64_t n = ht_dump_tree(&doc, 0, out, sizeof out - 1);
            out[n] = 0;
            const char *exp =
                "#document\n"
                "| <html>\n"
                "|   <head>\n"
                "|   <body>\n"
                "|     <p>\n"
                "|       <b>\n"
                "|         id=\"B\"\n"
                "|         <script>\n"
                "|           \"document.getElementById(\"A\").id = \"B\"\"\n"
                "|     <b>\n"
                "|       id=\"A\"\n"
                "|       \"TEXT\"\n";
            CHECK(eq_bytes((const char *)out, n, exp), "scripted_adoption01.dat");
            ht_tree_destroy(&p);
            ht_dom_destroy(&doc);
            CHECK(stats.live == 0, "m11b_adopt zero leaks");
        }

        /* 9b. scripted_ark.dat */
        {
            const char *src =
                "<p><font size=4><font size=4><font size=4><script>"
                "document.getElementsByTagName(\"font\")[2].setAttribute(\"size\", \"5\");"
                "</script><font size=4><p>X";
            ht_parser_t p;
            memset(&p, 0, sizeof p);
            CHECK(ht_dom_init(&doc, test_alloc, test_free, &stats) == 0, "m11b_ark dom_init");
            CHECK(ht_tree_init(&p, &doc, 1) == 0, "m11b_ark tree_init");
            ht_tree_set_pause_on_script(&p, 1);
            CHECK(ht_tree_feed(&p, (const uint8_t *)src, strlen(src)) == 0, "m11b_ark feed");
            ht_tree_end(&p);
            int pauses = 0;
            uint32_t s;
            while ((s = ht_tree_run(&p)) == HT_PARSE_STATUS_SCRIPT) {
                pauses++;
                uint32_t sc = ht_tree_script_node(&p);
                CHECK(sc != 0, "m11b_ark script node");
                uint32_t font2 = ht_dom_parent_of(&doc, sc);
                uint32_t size_atom = ht_dom_intern_atom(&doc, (const uint8_t *)"size", 4);
                CHECK(ht_dom_set_attr(&doc, font2, size_atom, HT_NS_HTML, (const uint8_t *)"5", 1) != 0,
                      "m11b_ark set size=5");
            }
            CHECK(s == HT_PARSE_STATUS_DONE && pauses == 1, "m11b_ark done");
            uint64_t n = ht_dump_tree(&doc, 0, out, sizeof out - 1);
            out[n] = 0;
            const char *exp =
                "#document\n"
                "| <html>\n"
                "|   <head>\n"
                "|   <body>\n"
                "|     <p>\n"
                "|       <font>\n"
                "|         size=\"4\"\n"
                "|         <font>\n"
                "|           size=\"4\"\n"
                "|           <font>\n"
                "|             size=\"5\"\n"
                "|             <script>\n"
                "|               \"document.getElementsByTagName(\"font\")[2].setAttribute(\"size\", \"5\");\"\n"
                "|             <font>\n"
                "|               size=\"4\"\n"
                "|     <p>\n"
                "|       <font>\n"
                "|         size=\"4\"\n"
                "|         <font>\n"
                "|           size=\"4\"\n"
                "|           <font>\n"
                "|             size=\"4\"\n"
                "|             \"X\"\n";
            CHECK(eq_bytes((const char *)out, n, exp), "scripted_ark.dat");
            ht_tree_destroy(&p);
            ht_dom_destroy(&doc);
            CHECK(stats.live == 0, "m11b_ark zero leaks");
        }

        /* 9c. scripted_foster01.dat case 1 (element) & case 2 (text) */
        {
            const char *foster_cases[2] = {
                "<table><tr><script>var t=document.querySelector('table');"
                "document.documentElement.remove();document.appendChild(t)</script><b>",
                "<table><tr><script>var t=document.querySelector('table');"
                "document.documentElement.remove();document.appendChild(t)</script>FOSTERTEXT"
            };
            const char *exp =
                "#document\n"
                "| <table>\n"
                "|   <tbody>\n"
                "|     <tr>\n"
                "|       <script>\n"
                "|         \"var t=document.querySelector('table');document.documentElement.remove();document.appendChild(t)\"\n";
            for (int ci = 0; ci < 2; ci++) {
                ht_parser_t p;
                memset(&p, 0, sizeof p);
                CHECK(ht_dom_init(&doc, test_alloc, test_free, &stats) == 0, "m11b_foster dom_init");
                CHECK(ht_tree_init(&p, &doc, 1) == 0, "m11b_foster tree_init");
                ht_tree_set_pause_on_script(&p, 1);
                CHECK(ht_tree_feed(&p, (const uint8_t *)foster_cases[ci], strlen(foster_cases[ci])) == 0,
                      "m11b_foster feed");
                ht_tree_end(&p);
                int pauses = 0;
                uint32_t s;
                while ((s = ht_tree_run(&p)) == HT_PARSE_STATUS_SCRIPT) {
                    pauses++;
                    uint32_t sc = ht_tree_script_node(&p);
                    CHECK(sc != 0, "m11b_foster script node");
                    uint32_t doc_root = ht_dom_root(&doc);
                    uint32_t html_el = ht_tree_root(&p);
                    uint32_t table_atom = ht_dom_intern_atom(&doc, (const uint8_t *)"table", 5);
                    uint32_t tbl = ht_dom_find_element(&doc, html_el, HT_NS_HTML, table_atom);
                    CHECK(tbl != 0, "m11b_foster find table");
                    CHECK(ht_dom_remove_child(&doc, doc_root, html_el) != 0, "m11b_foster remove html");
                    CHECK(ht_dom_append_child(&doc, doc_root, tbl) != 0, "m11b_foster append table");
                }
                CHECK(s == HT_PARSE_STATUS_DONE && pauses == 1, "m11b_foster done");
                uint64_t n = ht_dump_tree(&doc, 0, out, sizeof out - 1);
                out[n] = 0;
                CHECK(eq_bytes((const char *)out, n, exp),
                      ci == 0 ? "scripted_foster01.dat case 1" : "scripted_foster01.dat case 2");
                ht_tree_destroy(&p);
                ht_dom_destroy(&doc);
                CHECK(stats.live == 0, "m11b_foster zero leaks");
            }
        }

        /* 9d. scripted_webkit01.dat case 1 (single document.write) */
        {
            const char *src = "1<script>document.write(\"2\")</script>3";
            ht_parser_t p;
            memset(&p, 0, sizeof p);
            CHECK(ht_dom_init(&doc, test_alloc, test_free, &stats) == 0, "m11b_wk1 dom_init");
            CHECK(ht_tree_init(&p, &doc, 1) == 0, "m11b_wk1 tree_init");
            ht_tree_set_pause_on_script(&p, 1);
            CHECK(ht_tree_feed(&p, (const uint8_t *)src, strlen(src)) == 0, "m11b_wk1 feed");
            ht_tree_end(&p);
            int pauses = 0;
            uint32_t s;
            while ((s = ht_tree_run(&p)) == HT_PARSE_STATUS_SCRIPT) {
                pauses++;
                CHECK(ht_tree_script_node(&p) != 0, "m11b_wk1 script node");
                CHECK(ht_tree_insert_input(&p, (const uint8_t *)"2", 1) == 0, "m11b_wk1 insert");
            }
            CHECK(s == HT_PARSE_STATUS_DONE && pauses == 1, "m11b_wk1 done");
            uint64_t n = ht_dump_tree(&doc, 0, out, sizeof out - 1);
            out[n] = 0;
            const char *exp =
                "#document\n"
                "| <html>\n"
                "|   <head>\n"
                "|   <body>\n"
                "|     \"1\"\n"
                "|     <script>\n"
                "|       \"document.write(\"2\")\"\n"
                "|     \"23\"\n";
            CHECK(eq_bytes((const char *)out, n, exp), "scripted_webkit01.dat case 1");
            ht_tree_destroy(&p);
            ht_dom_destroy(&doc);
            CHECK(stats.live == 0, "m11b_wk1 zero leaks");
        }

        /* 9e. scripted_webkit01.dat case 2 (nested document.write) */
        {
            const char *src =
                "1<script>document.write(\"<script>document.write('2')</scr\"+ \"ipt>"
                "<script>document.write('3')</scr\" + \"ipt>\")</script>4";
            ht_parser_t p;
            memset(&p, 0, sizeof p);
            CHECK(ht_dom_init(&doc, test_alloc, test_free, &stats) == 0, "m11b_wk2 dom_init");
            CHECK(ht_tree_init(&p, &doc, 1) == 0, "m11b_wk2 tree_init");
            ht_tree_set_pause_on_script(&p, 1);
            CHECK(ht_tree_feed(&p, (const uint8_t *)src, strlen(src)) == 0, "m11b_wk2 feed");
            ht_tree_end(&p);
            int pauses = 0;
            uint32_t s;
            while ((s = ht_tree_run(&p)) == HT_PARSE_STATUS_SCRIPT) {
                pauses++;
                CHECK(ht_tree_script_node(&p) != 0, "m11b_wk2 script node");
                if (pauses == 1) {
                    const char *ins =
                        "<script>document.write('2')</script><script>document.write('3')</script>";
                    CHECK(ht_tree_insert_input(&p, (const uint8_t *)ins, strlen(ins)) == 0, "m11b_wk2 ins1");
                } else if (pauses == 2) {
                    CHECK(ht_tree_insert_input(&p, (const uint8_t *)"2", 1) == 0, "m11b_wk2 ins2");
                } else if (pauses == 3) {
                    CHECK(ht_tree_insert_input(&p, (const uint8_t *)"3", 1) == 0, "m11b_wk2 ins3");
                }
            }
            CHECK(s == HT_PARSE_STATUS_DONE && pauses == 3, "m11b_wk2 done");
            uint64_t n = ht_dump_tree(&doc, 0, out, sizeof out - 1);
            out[n] = 0;
            const char *exp =
                "#document\n"
                "| <html>\n"
                "|   <head>\n"
                "|   <body>\n"
                "|     \"1\"\n"
                "|     <script>\n"
                "|       \"document.write(\"<script>document.write('2')</scr\"+ \"ipt><script>document.write('3')</scr\" + \"ipt>\")\"\n"
                "|     <script>\n"
                "|       \"document.write('2')\"\n"
                "|     \"2\"\n"
                "|     <script>\n"
                "|       \"document.write('3')\"\n"
                "|     \"34\"\n";
            CHECK(eq_bytes((const char *)out, n, exp), "scripted_webkit01.dat case 2");
            ht_tree_destroy(&p);
            ht_dom_destroy(&doc);
            CHECK(stats.live == 0, "m11b_wk2 zero leaks");
        }
        /* 9g. Sequential document.write("A"); document.write("B") preserves order "AB" + CR/LF seam */
        {
            ht_parser_t p;
            CHECK(ht_dom_init(&doc, test_alloc, test_free, &stats) == 0, "m11b_seq init");
            CHECK(ht_tree_init(&p, &doc, 1) == 0, "m11b_seq pinit");
            ht_tree_set_pause_on_script(&p, 1);
            const char *src = "<script>x</script>";
            CHECK(ht_tree_feed(&p, (const uint8_t *)src, strlen(src)) == 0, "m11b_seq feed1");
            uint32_t s = ht_tree_run(&p);
            CHECK(s == HT_PARSE_STATUS_SCRIPT, "m11b_seq pause");
            CHECK(ht_tree_insert_input(&p, (const uint8_t *)"A", 1) == 0, "m11b_seq ins A");
            CHECK(ht_tree_insert_input(&p, (const uint8_t *)"B\r", 2) == 0, "m11b_seq ins B\\r");
            CHECK(ht_tree_feed(&p, (const uint8_t *)"\nC", 2) == 0, "m11b_seq feed \\nC");
            ht_tree_end(&p);
            do { s = ht_tree_run(&p); } while (s == HT_PARSE_STATUS_NEED_MORE);
            CHECK(s == HT_PARSE_STATUS_DONE, "m11b_seq done");
            uint64_t n = ht_serialize_html(&doc, 0, out, sizeof out - 1, 1);
            out[n] = 0;
            CHECK(strstr((const char *)out, "<body>AB\nC</body>") != NULL, "sequential insert_input preserves AB\\nC");
            ht_tree_destroy(&p);
            ht_dom_destroy(&doc);
            CHECK(stats.live == 0, "m11b_seq zero leaks");
        }
        /* 9h. Fragment parsing with pause_on_script=1 does NOT pause on <script> (WHATWG §13.4) */
        {
            ht_parser_t p;
            CHECK(ht_dom_init(&doc, test_alloc, test_free, &stats) == 0, "m11b_frag init");
            uint32_t div_a = ht_dom_intern_atom(&doc, (const uint8_t *)"div", 3);
            CHECK(ht_tree_fragment_init(&p, &doc, HT_NS_HTML, div_a, 1) == 0, "m11b_frag finit");
            ht_tree_set_pause_on_script(&p, 1);
            const char *src = "<script>x</script>Y";
            CHECK(ht_tree_feed(&p, (const uint8_t *)src, strlen(src)) == 0, "m11b_frag feed");
            ht_tree_end(&p);
            uint32_t s = ht_tree_run(&p);
            CHECK(s == HT_PARSE_STATUS_DONE && ht_tree_script_node(&p) == 0, "fragment script must not pause");
            ht_tree_destroy(&p);
            ht_dom_destroy(&doc);
            CHECK(stats.live == 0, "m11b_frag zero leaks");
        }
    }

    /* 10. WHATWG CJK multi-byte decoders + HTML parsing with CJK meta charsets */
    {
        memset(&doc, 0, sizeof doc);
        CHECK(ht_dom_init(&doc, test_alloc, test_free, &stats) == 0, "cjk dom_init");

        /* GBK / gb18030 (same decoder): Euro, 2-byte Chinese, 4-byte U+20000,
         * 4-byte U+0080, malformed 4-byte pushback. */
        static const uint8_t gb_euro[] = { 0x80 };
        CHECK_DECODE(HT_ENC_GBK, gb_euro, "\xE2\x82\xAC");
        CHECK_DECODE(HT_ENC_GB18030, gb_euro, "\xE2\x82\xAC");

        static const uint8_t gb_zhongwen[] = { 0xD6, 0xD0, 0xCE, 0xC4 };
        CHECK_DECODE(HT_ENC_GBK, gb_zhongwen, "\xE4\xB8\xAD\xE6\x96\x87");
        CHECK_DECODE(HT_ENC_GB18030, gb_zhongwen, "\xE4\xB8\xAD\xE6\x96\x87");

        static const uint8_t gb_supp[] = { 0x95, 0x32, 0x82, 0x36 };
        CHECK_DECODE(HT_ENC_GB18030, gb_supp, "\xF0\xA0\x80\x80");

        static const uint8_t gb_u80[] = { 0x81, 0x30, 0x81, 0x30 };
        CHECK_DECODE(HT_ENC_GB18030, gb_u80, "\xC2\x80");

        static const uint8_t gb_bad4[] = { 0x81, 0x30, 0x41 };
        CHECK_DECODE(HT_ENC_GB18030, gb_bad4, "\xEF\xBF\xBD" "0A");

        /* Big5: Traditional Chinese, 2-codepoint pointer 1133, supplementary CJK */
        static const uint8_t big5_zhongwen[] = { 0xA4, 0xA4, 0xA4, 0xE5 };
        CHECK_DECODE(HT_ENC_BIG5, big5_zhongwen, "\xE4\xB8\xAD\xE6\x96\x87");

        static const uint8_t big5_special[] = { 0x88, 0x62 };
        CHECK_DECODE(HT_ENC_BIG5, big5_special, "\xC3\x8A\xCC\x84");

        static const uint8_t big5_supp[] = { 0x87, 0x45 };
        CHECK_DECODE(HT_ENC_BIG5, big5_supp, "\xF0\xA7\x89\xA7");

        /* EUC-JP: JIS X 0208, half-width katakana, JIS X 0212 */
        static const uint8_t eucjp_kyo[] = { 0xB5, 0xFE };
        CHECK_DECODE(HT_ENC_EUC_JP, eucjp_kyo, "\xE4\xBA\xAC");

        static const uint8_t eucjp_kata[] = { 0x8E, 0xB1 };
        CHECK_DECODE(HT_ENC_EUC_JP, eucjp_kata, "\xEF\xBD\xB1");

        static const uint8_t eucjp_jis0212[] = { 0x8F, 0xB0, 0xA1 };
        CHECK_DECODE(HT_ENC_EUC_JP, eucjp_jis0212, "\xE4\xB8\x82");

        /* Shift_JIS: Japanese, half-width katakana, PUA, U+0080 */
        static const uint8_t sjis_nihongo[] = { 0x93, 0xFA, 0x96, 0x7B, 0x8C, 0xEA };
        CHECK_DECODE(HT_ENC_SHIFT_JIS, sjis_nihongo, "\xE6\x97\xA5\xE6\x9C\xAC\xE8\xAA\x9E");

        static const uint8_t sjis_kata[] = { 0xB1 };
        CHECK_DECODE(HT_ENC_SHIFT_JIS, sjis_kata, "\xEF\xBD\xB1");

        static const uint8_t sjis_pua[] = { 0xF0, 0x40 };
        CHECK_DECODE(HT_ENC_SHIFT_JIS, sjis_pua, "\xEE\x80\x80");

        static const uint8_t sjis_80[] = { 0x80 };
        CHECK_DECODE(HT_ENC_SHIFT_JIS, sjis_80, "\xC2\x80");

        /* ISO-2022-JP: JIS X 0208 escape, Roman, Katakana, ASCII, double-escape error */
        static const uint8_t iso_nihongo[] = {
            0x1B, 0x24, 0x42, 0x46, 0x7C, 0x4B, 0x5C, 0x38, 0x6C, 0x1B, 0x28, 0x42
        };
        CHECK_DECODE(HT_ENC_ISO_2022_JP, iso_nihongo, "\xE6\x97\xA5\xE6\x9C\xAC\xE8\xAA\x9E");

        static const uint8_t iso_roman[] = {
            0x1B, 0x28, 0x4A, 0x5C, 0x7E, 0x1B, 0x28, 0x42
        };
        CHECK_DECODE(HT_ENC_ISO_2022_JP, iso_roman, "\xC2\xA5\xE2\x80\xBE");

        static const uint8_t iso_kata[] = { 0x1B, 0x28, 0x49, 0x31, 0x1B, 0x28, 0x42 };
        CHECK_DECODE(HT_ENC_ISO_2022_JP, iso_kata, "\xEF\xBD\xB1");

        static const uint8_t iso_ascii[] = { 'a', 'b', 'c' };
        CHECK_DECODE(HT_ENC_ISO_2022_JP, iso_ascii, "abc");

        static const uint8_t iso_double_esc[] = { 0x1B, 0x28, 0x42, 0x1B, 0x28, 0x42 };
        CHECK_DECODE(HT_ENC_ISO_2022_JP, iso_double_esc, "\xEF\xBF\xBD");

        /* EUC-KR: Korean */
        static const uint8_t euckr_hangul[] = { 0xC7, 0xD1, 0xB1, 0xDB };
        CHECK_DECODE(HT_ENC_EUC_KR, euckr_hangul, "\xED\x95\x9C\xEA\xB8\x80");

        /* Full ht_parse_html with <meta charset=shift_jis> */
        {
            const uint8_t sjis_html[] = {
                '<', 'm', 'e', 't', 'a', ' ', 'c', 'h', 'a', 'r', 's', 'e', 't', '=',
                's', 'h', 'i', 'f', 't', '_', 'j', 'i', 's', '>', '<', 'p', '>',
                0x93, 0xFA, 0x96, 0x7B, 0x8C, 0xEA, '<', '/', 'p', '>'
            };
            uint32_t hroot = ht_parse_html(&doc, sjis_html, sizeof sjis_html, 0, 1);
            CHECK(hroot != 0, "parse shift_jis html");
            uint32_t p_atom2 = ht_dom_intern_atom(&doc, (const uint8_t *)"p", 1);
            uint32_t p_el = ht_dom_find_element(&doc, hroot, HT_NS_HTML, p_atom2);
            CHECK(p_el != 0, "find p in shift_jis html");
            uint32_t txt = ht_dom_first_child_of(&doc, p_el);
            ht_str_view_t tv = ht_dom_node_text(&doc, txt);
            CHECK(tv.len == 9 && memcmp(tv.ptr, "\xE6\x97\xA5\xE6\x9C\xAC\xE8\xAA\x9E", 9) == 0,
                  "shift_jis html text");
            uint64_t hlen = ht_serialize_html(&doc, 0, out, sizeof out - 1, 1);
            CHECK(hlen < sizeof out, "serialize shift_jis html len");
            out[hlen] = 0;
            CHECK(strstr((const char *)out, "<p>\xE6\x97\xA5\xE6\x9C\xAC\xE8\xAA\x9E</p>") != NULL,
                  "serialize shift_jis html");
            ht_dom_reset(&doc);
        }

        /* Full ht_parse_html with <meta charset=euc-jp> */
        {
            const uint8_t eucjp_html[] = {
                '<', 'm', 'e', 't', 'a', ' ', 'c', 'h', 'a', 'r', 's', 'e', 't', '=',
                'e', 'u', 'c', '-', 'j', 'p', '>', '<', 'p', '>',
                0xB5, 0xFE, '<', '/', 'p', '>'
            };
            uint32_t hroot = ht_parse_html(&doc, eucjp_html, sizeof eucjp_html, 0, 1);
            CHECK(hroot != 0, "parse euc-jp html");
            uint32_t p_atom2 = ht_dom_intern_atom(&doc, (const uint8_t *)"p", 1);
            uint32_t p_el = ht_dom_find_element(&doc, hroot, HT_NS_HTML, p_atom2);
            CHECK(p_el != 0, "find p in euc-jp html");
            uint32_t txt = ht_dom_first_child_of(&doc, p_el);
            ht_str_view_t tv = ht_dom_node_text(&doc, txt);
            CHECK(tv.len == 3 && memcmp(tv.ptr, "\xE4\xBA\xAC", 3) == 0, "euc-jp html text");
            uint64_t hlen = ht_serialize_html(&doc, 0, out, sizeof out - 1, 1);
            CHECK(hlen < sizeof out, "serialize euc-jp html len");
            out[hlen] = 0;
            CHECK(strstr((const char *)out, "<p>\xE4\xBA\xAC</p>") != NULL,
                  "serialize euc-jp html");
            ht_dom_reset(&doc);
        }
        CHECK(stats.live == 0, "cjk tests zero leaks");
    }

    /* 11. M13a: DOM Core ergonomics (set_text, get_element_by_id, has_class,
     *     clone_node, text_content, set_inner_html) */
    {
        memset(&doc, 0, sizeof doc);
        CHECK(ht_dom_init(&doc, test_alloc, test_free, &stats) == 0, "m13a dom_init");
        const char *src =
            "<!doctype html>"
            "<div id=\"outer\" class=\" \talpha\n\r\fbeta-2  gamma \">"
            "Hello <!--ignored--><span id=\"inner\" class=\"alpha-x\">world</span>"
            "<template id=\"tpl\"><b>tmpl-text</b></template>"
            "</div>";
        uint32_t hroot = ht_parse_html(&doc, (const uint8_t *)src, strlen(src), 0, 1);
        CHECK(hroot != 0, "m13a parse");

        /* get_element_by_id */
        uint32_t outer = ht_dom_get_element_by_id(&doc, 0, (const uint8_t *)"outer", 5);
        CHECK(outer != 0, "get_element_by_id outer from doc root");
        CHECK(ht_dom_get_element_by_id(&doc, outer, (const uint8_t *)"outer", 5) == outer,
              "get_element_by_id matches start itself");
        uint32_t inner = ht_dom_get_element_by_id(&doc, outer, (const uint8_t *)"inner", 5);
        CHECK(inner != 0 && inner != outer, "get_element_by_id inner under outer");
        CHECK(ht_dom_get_element_by_id(&doc, inner, (const uint8_t *)"outer", 5) == 0,
              "get_element_by_id does not escape subtree");
        CHECK(ht_dom_get_element_by_id(&doc, 0, (const uint8_t *)"missing", 7) == 0,
              "get_element_by_id miss");
        CHECK(ht_dom_get_element_by_id(&doc, 0, (const uint8_t *)"", 0) == 0,
              "get_element_by_id empty");
        uint32_t tpl = ht_dom_get_element_by_id(&doc, 0, (const uint8_t *)"tpl", 3);
        CHECK(tpl != 0, "get_element_by_id tpl");

        /* has_class */
        CHECK(ht_dom_has_class(&doc, outer, (const uint8_t *)"alpha", 5) == 1, "has_class alpha");
        CHECK(ht_dom_has_class(&doc, outer, (const uint8_t *)"beta-2", 6) == 1, "has_class beta-2");
        CHECK(ht_dom_has_class(&doc, outer, (const uint8_t *)"gamma", 5) == 1, "has_class gamma");
        CHECK(ht_dom_has_class(&doc, outer, (const uint8_t *)"beta", 4) == 0,
              "has_class partial prefix non-match");
        CHECK(ht_dom_has_class(&doc, outer, (const uint8_t *)"lpha", 4) == 0,
              "has_class partial suffix non-match");
        CHECK(ht_dom_has_class(&doc, outer, (const uint8_t *)"", 0) == 0, "has_class empty");
        CHECK(ht_dom_has_class(&doc, inner, (const uint8_t *)"alpha", 5) == 0,
              "has_class inner alpha prefix non-match");
        CHECK(ht_dom_has_class(&doc, inner, (const uint8_t *)"alpha-x", 7) == 1,
              "has_class inner alpha-x");
        CHECK(ht_dom_has_class(&doc, tpl, (const uint8_t *)"alpha", 5) == 0,
              "has_class element without class");

        /* text_content: buffer sizing, truncation, full content, leaf nodes */
        uint64_t tc_req = ht_dom_text_content(&doc, outer, NULL, 0);
        CHECK(tc_req == 11, "text_content required length (Hello world, skips comment & template)");
        uint8_t tc_small[5];
        memset(tc_small, 0xCC, sizeof tc_small);
        CHECK(ht_dom_text_content(&doc, outer, tc_small, sizeof tc_small) == 11,
              "text_content truncated returns required len");
        CHECK(memcmp(tc_small, "Hello", 5) == 0, "text_content truncated prefix");
        uint8_t tc_buf[64];
        uint64_t tc_n = ht_dom_text_content(&doc, outer, tc_buf, sizeof tc_buf);
        CHECK(eq_bytes((const char *)tc_buf, tc_n, "Hello world"), "text_content exact");

        uint32_t txt_node = ht_dom_first_child_of(&doc, outer);
        uint32_t cmt_node = ht_dom_next_sibling_of(&doc, txt_node);
        uint64_t cmt_n = ht_dom_text_content(&doc, cmt_node, tc_buf, sizeof tc_buf);
        CHECK(eq_bytes((const char *)tc_buf, cmt_n, "ignored"), "text_content on comment");
        CHECK(ht_dom_text_content(&doc, ht_dom_doctype(&doc), tc_buf, sizeof tc_buf) == 0,
              "text_content on doctype is 0");

        /* set_text + MUT_TEXT mutation hook */
        mut_log_t mlog;
        memset(&mlog, 0, sizeof mlog);
        ht_mutation_hooks_t mhooks = { test_mut_cb, &mlog };
        ht_dom_set_mutation_hooks(&doc, &mhooks);

        CHECK(ht_dom_set_text(&doc, outer, (const uint8_t *)"nope", 4) == 0,
              "set_text rejects element");
        CHECK(mlog.texts == 0, "set_text rejected does not fire hook");

        CHECK(ht_dom_set_text(&doc, txt_node, (const uint8_t *)"Greetings ", 10) == 1,
              "set_text on text node");
        CHECK(mlog.texts == 1 && mlog.last_node == txt_node, "MUT_TEXT fired on text");
        CHECK(ht_dom_set_text(&doc, cmt_node, (const uint8_t *)"newcmt", 6) == 1,
              "set_text on comment node");
        CHECK(mlog.texts == 2 && mlog.last_node == cmt_node, "MUT_TEXT fired on comment");

        uint32_t pi_node = ht_dom_create_pi(&doc, (const uint8_t *)"xml-pi", 6,
                                            (const uint8_t *)"old", 3);
        CHECK(pi_node != 0, "create_pi for set_text");
        CHECK(ht_dom_set_text(&doc, pi_node, (const uint8_t *)"updated", 7) == 1,
              "set_text on PI node");
        CHECK(mlog.texts == 3 && mlog.last_node == pi_node, "MUT_TEXT fired on PI");
        ht_str_view_t piv = ht_dom_node_text(&doc, pi_node);
        CHECK(piv.len == 7 && memcmp(piv.ptr, "updated", 7) == 0, "PI payload updated");

        tc_n = ht_dom_text_content(&doc, outer, tc_buf, sizeof tc_buf);
        CHECK(eq_bytes((const char *)tc_buf, tc_n, "Greetings world"),
              "text_content reflects set_text");

        /* clone_node: shallow + deep + <template> contents + PI/DOCTYPE */
        uint32_t shallow = ht_dom_clone_node(&doc, outer, 0);
        CHECK(shallow != 0 && shallow != outer, "clone_node shallow");
        CHECK(ht_dom_parent_of(&doc, shallow) == 0, "shallow clone detached");
        CHECK(ht_dom_first_child_of(&doc, shallow) == 0, "shallow clone has no children");
        CHECK(ht_dom_has_class(&doc, shallow, (const uint8_t *)"gamma", 5) == 1,
              "shallow clone preserves class attr & flag");
        CHECK(ht_dom_get_element_by_id(&doc, shallow, (const uint8_t *)"outer", 5) == shallow,
              "shallow clone preserves id attr & flag");

        uint32_t shallow_tpl = ht_dom_clone_node(&doc, tpl, 0);
        CHECK(shallow_tpl != 0, "clone_node shallow template");
        uint32_t shallow_tc = ht_dom_template_content(&doc, shallow_tpl);
        CHECK(shallow_tc != 0 && ht_dom_first_child_of(&doc, shallow_tc) == 0,
              "shallow template clone has empty content");

        uint32_t deep = ht_dom_clone_node(&doc, outer, 1);
        CHECK(deep != 0 && deep != outer, "clone_node deep");
        CHECK(ht_dom_parent_of(&doc, deep) == 0, "deep clone detached");
        uint8_t ser_orig[1024], ser_clone[1024];
        uint64_t l_orig = ht_serialize_html(&doc, outer, ser_orig, sizeof ser_orig, 1);
        uint64_t l_clone = ht_serialize_html(&doc, deep, ser_clone, sizeof ser_clone, 1);
        CHECK(l_orig == l_clone && memcmp(ser_orig, ser_clone, (size_t)l_orig) == 0,
              "deep clone serializes identically (incl. <template> contents)");
        uint32_t deep_tpl = ht_dom_get_element_by_id(&doc, deep, (const uint8_t *)"tpl", 3);
        CHECK(deep_tpl != 0 && deep_tpl != tpl, "deep clone has distinct template node");
        CHECK(ht_dom_template_content(&doc, deep_tpl) != ht_dom_template_content(&doc, tpl),
              "deep clone has distinct template content docfrag");
        CHECK(ht_dom_clone_node(&doc, ht_dom_root(&doc), 1) == 0,
              "clone_node on document root returns 0");

        /* set_inner_html: normal element + <template> + non-element */
        uint32_t prev_ins = mlog.inserts;
        const char *new_inner = "<p>replaced</p><em>ok</em>";
        CHECK(ht_dom_set_inner_html(&doc, outer, (const uint8_t *)new_inner, strlen(new_inner), 1) == 1,
              "set_inner_html on div");
        CHECK(mlog.inserts == prev_ins + 1 && mlog.last_node == outer,
              "set_inner_html fires MUT_INSERT on element");
        uint64_t fl = ht_serialize_fragment(&doc, outer, out, sizeof out - 1, 1);
        out[fl] = 0;
        CHECK(eq_bytes((const char *)out, fl, "<p>replaced</p><em>ok</em>"),
              "set_inner_html div serialized");

        const char *new_tpl = "<i>inside-tpl</i>";
        CHECK(ht_dom_set_inner_html(&doc, deep_tpl, (const uint8_t *)new_tpl, strlen(new_tpl), 1) == 1,
              "set_inner_html on template");
        CHECK(ht_dom_first_child_of(&doc, deep_tpl) == 0,
              "set_inner_html on template keeps direct children empty");
        fl = ht_serialize_fragment(&doc, deep_tpl, out, sizeof out - 1, 1);
        out[fl] = 0;
        CHECK(eq_bytes((const char *)out, fl, "<i>inside-tpl</i>"),
              "set_inner_html template serialized");

        CHECK(ht_dom_set_inner_html(&doc, txt_node, (const uint8_t *)"<b>x</b>", 8, 1) == 0,
              "set_inner_html rejects text node");
        CHECK(ht_dom_set_inner_html(&doc, outer, NULL, 5, 1) == 0,
              "set_inner_html rejects NULL src with non-zero len");
        CHECK(ht_dom_text_content(&doc, ht_dom_root(&doc), out, sizeof out) == 0,
              "text_content on Document node returns 0 per WHATWG DOM");

        /* M14: optional max_depth cap & 100-attr Bloom duplicate dedup */
        {
            ht_dom_destroy(&doc);
            CHECK(ht_dom_init(&doc, test_alloc, test_free, &stats) == 0, "m14 max_depth init");
            ht_parser_t p;
            CHECK(ht_tree_init(&p, &doc, 1) == 0, "m14 max_depth pinit");
            ht_tree_set_max_depth(&p, 5);
            const char *deep_in = "<div><div><div><div><div><div><br><br><img alt=z><script>ok</script><span>x</span></div></div></div></div></div></div>";
            CHECK(ht_tree_feed(&p, (const uint8_t *)deep_in, strlen(deep_in)) == 0, "m14 feed");
            ht_tree_end(&p);
            uint32_t st;
            do { st = ht_tree_run(&p); } while (st == HT_PARSE_STATUS_NEED_MORE);
            CHECK(st == HT_PARSE_STATUS_DONE, "m14 max_depth done");
            /* Verify maximum depth <= 5 + leaf */
            uint32_t span_a = ht_dom_intern_atom(&doc, (const uint8_t *)"span", 4);
            uint32_t sp = ht_dom_find_element(&doc, ht_tree_root(&p), HT_NS_HTML, span_a);
            CHECK(sp != 0, "m14 span exists");
            uint32_t d = 0, cur = sp;
            while (cur != 0) { d++; cur = ht_dom_parent_of(&doc, cur); }
            CHECK(d <= 7, "m14 max_depth bounded nesting");
            ht_tree_destroy(&p);
            ht_dom_destroy(&doc);
            CHECK(stats.live == 0, "m14 max_depth zero leaks");

            /* 100 unique + 100 duplicate attributes exercising 64-bit Bloom collisions */
            char attr_html[4096];
            size_t pos = (size_t)snprintf(attr_html, sizeof attr_html, "<div");
            for (int i = 0; i < 100; i++)
                pos += (size_t)snprintf(attr_html + pos, sizeof attr_html - pos, " a%d=\"v%d\"", i, i);
            for (int i = 0; i < 100; i++)
                pos += (size_t)snprintf(attr_html + pos, sizeof attr_html - pos, " a%d=\"dup%d\"", i, i);
            pos += (size_t)snprintf(attr_html + pos, sizeof attr_html - pos, "></div>");
            CHECK(ht_dom_init(&doc, test_alloc, test_free, &stats) == 0, "m14 bloom init");
            uint32_t r = ht_parse_utf8(&doc, (const uint8_t *)attr_html, pos, 1);
            CHECK(r != 0, "m14 bloom parse");
            uint32_t dv = ht_dom_find_element(&doc, r, HT_NS_HTML, ht_dom_intern_atom(&doc, (const uint8_t *)"div", 3));
            CHECK(dv != 0 && ht_dom_node_attr_count(ht_dom_node(&doc, dv)) == 100, "m14 bloom exact 100 unique attrs");
            uint32_t a42 = ht_dom_intern_atom(&doc, (const uint8_t *)"a42", 3);
            ht_str_view_t v42 = ht_dom_get_attr(&doc, dv, a42, HT_NS_HTML);
            CHECK(v42.len == 3 && memcmp(v42.ptr, "v42", 3) == 0, "m14 bloom keeps first value");
            ht_dom_destroy(&doc);
            CHECK(stats.live == 0, "m14 bloom zero leaks");
        }

        /* M15: Declarative Shadow DOM (parse, DOM API, clone, serialize) */
        {
            /* 1. Open & closed DSD with all flags + light DOM coexistence */
            ht_dom_destroy(&doc);
            CHECK(ht_dom_init(&doc, test_alloc, test_free, &stats) == 0, "m15 init");
            const char *dsd1 =
                "<div id=h1><template shadowrootmode=OPEN shadowrootdelegatesfocus shadowrootclonable "
                "shadowrootserializable shadowrootslotassignment=manual><span>shadow</span></template>"
                "<p>light</p></div>"
                "<article id=h2><template shadowrootmode=closed><b>s2</b></template><i>l2</i></article>";
            uint32_t r15 = ht_parse_utf8(&doc, (const uint8_t *)dsd1, strlen(dsd1), 1);
            CHECK(r15 != 0, "m15 parse dsd1");
            uint32_t p_atom15 = ht_dom_intern_atom(&doc, (const uint8_t *)"p", 1);
            uint32_t div_atom15 = ht_dom_intern_atom(&doc, (const uint8_t *)"div", 3);
            uint32_t tpl_atom15 = ht_dom_intern_atom(&doc, (const uint8_t *)"template", 8);
            uint32_t span_atom15 = ht_dom_intern_atom(&doc, (const uint8_t *)"span", 4);
            uint32_t i_atom15 = ht_dom_intern_atom(&doc, (const uint8_t *)"i", 1);

            uint32_t h1 = ht_dom_get_element_by_id(&doc, 0, (const uint8_t *)"h1", 2);
            CHECK(h1 != 0, "m15 h1 found");
            uint32_t sr1 = ht_dom_shadow_root(&doc, h1);
            CHECK(sr1 != 0, "m15 h1 shadow root attached");
            CHECK(ht_dom_node_kind(ht_dom_node(&doc, sr1)) == HT_NODE_DOCFRAG,
                  "m15 shadow root is docfrag");
            uint32_t sf1 = ht_dom_shadow_flags(&doc, sr1);
            CHECK(sf1 == (HT_SHADOW_DECLARATIVE | HT_SHADOW_MODE_OPEN | HT_SHADOW_DELEGATES_FOCUS |
                          HT_SHADOW_CLONABLE | HT_SHADOW_SERIALIZABLE | HT_SHADOW_SLOT_MANUAL),
                  "m15 h1 all shadow flags");
            CHECK(ht_dom_shadow_host(&doc, sr1) == h1, "m15 sr1 host lookup");
            CHECK(ht_dom_shadow_root(&doc, sr1) == 0, "m15 shadow root is not a host");
            CHECK(ht_dom_shadow_host(&doc, h1) == 0 && ht_dom_shadow_flags(&doc, h1) == 0,
                  "m15 non-shadow lookups return 0");
            CHECK(ht_dom_find_element(&doc, h1, HT_NS_HTML, tpl_atom15) == 0,
                  "m15 no template child left on h1");
            uint32_t h1c = ht_dom_first_child_of(&doc, h1);
            CHECK(h1c != 0 && ht_dom_node_name_atom(ht_dom_node(&doc, h1c)) == p_atom15 &&
                  ht_dom_next_sibling_of(&doc, h1c) == 0,
                  "m15 h1 light DOM just <p>");
            CHECK(ht_dom_find_element(&doc, sr1, HT_NS_HTML, span_atom15) != 0,
                  "m15 h1 shadow content span");
            char tbuf[128];
            uint64_t tlen15 = ht_dom_text_content(&doc, sr1, (uint8_t *)tbuf, sizeof tbuf);
            CHECK(eq_bytes(tbuf, tlen15, "shadow"), "m15 h1 shadow text");

            uint32_t h2 = ht_dom_get_element_by_id(&doc, 0, (const uint8_t *)"h2", 2);
            CHECK(h2 != 0, "m15 h2 found");
            uint32_t sr2 = ht_dom_shadow_root(&doc, h2);
            CHECK(sr2 != 0 && sr2 != sr1, "m15 h2 shadow root");
            CHECK(ht_dom_shadow_flags(&doc, sr2) ==
                  (HT_SHADOW_DECLARATIVE | HT_SHADOW_MODE_CLOSED),
                  "m15 h2 closed shadow flags");
            CHECK(ht_dom_shadow_host(&doc, sr2) == h2, "m15 sr2 host lookup");
            CHECK(ht_dom_find_element(&doc, h2, HT_NS_HTML, tpl_atom15) == 0,
                  "m15 no template child left on h2");
            uint32_t h2c = ht_dom_first_child_of(&doc, h2);
            CHECK(h2c != 0 && ht_dom_node_name_atom(ht_dom_node(&doc, h2c)) == i_atom15 &&
                  ht_dom_next_sibling_of(&doc, h2c) == 0,
                  "m15 h2 light DOM just <i>");
            tlen15 = ht_dom_text_content(&doc, sr2, (uint8_t *)tbuf, sizeof tbuf);
            CHECK(eq_bytes(tbuf, tlen15, "s2"), "m15 h2 shadow text");
            ht_dom_destroy(&doc);
            CHECK(stats.live == 0, "m15 flags zero leaks");

            /* 2. Nested DSD parse + include_shadow serialize roundtrip */
            CHECK(ht_dom_init(&doc, test_alloc, test_free, &stats) == 0, "m15 nested init");
            const char *nested_html =
                "<div id=outer><template shadowrootmode=open shadowrootserializable>"
                "<span id=innerHost><template shadowrootmode=open shadowrootserializable>"
                "<b>deep</b></template><em>inner-light</em></span>"
                "</template><p>outer-light</p></div>";
            r15 = ht_parse_utf8(&doc, (const uint8_t *)nested_html, strlen(nested_html), 1);
            CHECK(r15 != 0, "m15 nested parse");
            uint32_t outer_host = ht_dom_get_element_by_id(&doc, 0, (const uint8_t *)"outer", 5);
            uint32_t outer_sr = ht_dom_shadow_root(&doc, outer_host);
            CHECK(outer_sr != 0, "m15 outer shadow root");
            uint32_t inner_host = ht_dom_get_element_by_id(&doc, outer_sr, (const uint8_t *)"innerHost", 9);
            CHECK(inner_host != 0 && inner_host != outer_host, "m15 inner host in shadow DOM");
            uint32_t inner_sr = ht_dom_shadow_root(&doc, inner_host);
            CHECK(inner_sr != 0 && inner_sr != outer_sr, "m15 inner shadow root");
            CHECK(ht_dom_shadow_flags(&doc, inner_sr) ==
                  (HT_SHADOW_DECLARATIVE | HT_SHADOW_MODE_OPEN | HT_SHADOW_SERIALIZABLE),
                  "m15 inner shadow flags");
            tlen15 = ht_dom_text_content(&doc, inner_sr, (uint8_t *)tbuf, sizeof tbuf);
            CHECK(eq_bytes(tbuf, tlen15, "deep"), "m15 inner shadow text");

            const char *exp_nested_shadow =
                "<html><head></head><body><div id=\"outer\">"
                "<template shadowrootmode=\"open\" shadowrootserializable=\"\">"
                "<span id=\"innerHost\">"
                "<template shadowrootmode=\"open\" shadowrootserializable=\"\">"
                "<b>deep</b></template><em>inner-light</em></span>"
                "</template><p>outer-light</p></div></body></html>";
            uint8_t saved[1024];
            uint64_t nl = ht_serialize_html_shadow(&doc, 0, saved, sizeof saved - 1, 1, 1);
            CHECK(nl < sizeof saved, "m15 nested shadow serialize len");
            saved[nl] = 0;
            CHECK(eq_bytes((const char *)saved, nl, exp_nested_shadow),
                  "m15 nested shadow serialize");
            uint64_t nl0 = ht_serialize_html_shadow(&doc, 0, out, sizeof out - 1, 1, 0);
            out[nl0] = 0;
            CHECK(eq_bytes((const char *)out, nl0,
                           "<html><head></head><body><div id=\"outer\"><p>outer-light</p></div></body></html>"),
                  "m15 nested serialize include_shadow=0 omits shadow");
            /* Re-parse the include_shadow output and confirm identical serialization */
            ht_dom_destroy(&doc);
            CHECK(stats.live == 0, "m15 nested destroy zero leaks");
            CHECK(ht_dom_init(&doc, test_alloc, test_free, &stats) == 0, "m15 nested reinit");
            r15 = ht_parse_utf8(&doc, saved, nl, 1);
            CHECK(r15 != 0, "m15 nested reparse");
            uint64_t nl2 = ht_serialize_html_shadow(&doc, 0, out, sizeof out - 1, 1, 1);
            out[nl2] = 0;
            CHECK(nl2 == nl && eq_bytes((const char *)out, nl2, exp_nested_shadow),
                  "m15 nested serialize roundtrip");
            ht_dom_destroy(&doc);
            CHECK(stats.live == 0, "m15 nested roundtrip zero leaks");

            /* 3. Deep 64-level nested DSD (iterative O(1)-stack) + roundtrip */
            CHECK(ht_dom_init(&doc, test_alloc, test_free, &stats) == 0, "m15 deep init");
            char deep_html[16384];
            size_t dp = 0;
            for (int i = 0; i < 64; i++) {
                dp += (size_t)snprintf(deep_html + dp, sizeof deep_html - dp,
                    "<div><template shadowrootmode=open shadowrootserializable>");
            }
            dp += (size_t)snprintf(deep_html + dp, sizeof deep_html - dp, "<span>deepest</span>");
            for (int i = 0; i < 64; i++) {
                dp += (size_t)snprintf(deep_html + dp, sizeof deep_html - dp,
                    "</template></div>");
            }
            r15 = ht_parse_utf8(&doc, (const uint8_t *)deep_html, dp, 1);
            CHECK(r15 != 0, "m15 deep parse");
            uint32_t dhost = ht_dom_find_element(&doc, r15, HT_NS_HTML, div_atom15);
            CHECK(dhost != 0, "m15 deep outer div");
            for (int i = 0; i < 64; i++) {
                uint32_t dsr = ht_dom_shadow_root(&doc, dhost);
                CHECK(dsr != 0, "m15 deep shadow root at level");
                CHECK(ht_dom_shadow_flags(&doc, dsr) ==
                      (HT_SHADOW_DECLARATIVE | HT_SHADOW_MODE_OPEN | HT_SHADOW_SERIALIZABLE),
                      "m15 deep shadow flags");
                uint32_t dfc = ht_dom_first_child_of(&doc, dsr);
                CHECK(dfc != 0, "m15 deep content child");
                if (i < 63) {
                    CHECK(ht_dom_node_kind(ht_dom_node(&doc, dfc)) == HT_NODE_ELEMENT &&
                          ht_dom_node_name_atom(ht_dom_node(&doc, dfc)) == div_atom15 &&
                          ht_dom_shadow_root(&doc, dfc) != 0,
                          "m15 deep nested host div");
                    dhost = dfc;
                } else {
                    CHECK(ht_dom_node_kind(ht_dom_node(&doc, dfc)) == HT_NODE_ELEMENT &&
                          ht_dom_node_name_atom(ht_dom_node(&doc, dfc)) == span_atom15,
                          "m15 deep innermost span");
                    tlen15 = ht_dom_text_content(&doc, dsr, (uint8_t *)tbuf, sizeof tbuf);
                    CHECK(eq_bytes(tbuf, tlen15, "deepest"), "m15 deep innermost text");
                }
            }
            uint8_t *deep_buf = (uint8_t *)malloc(16384);
            CHECK(deep_buf != NULL, "m15 deep malloc");
            uint64_t dlen1 = ht_serialize_html_shadow(&doc, 0, deep_buf, 16383, 1, 1);
            CHECK(dlen1 < 16384, "m15 deep serialize len");
            ht_dom_destroy(&doc);
            CHECK(stats.live == 0, "m15 deep destroy zero leaks");
            CHECK(ht_dom_init(&doc, test_alloc, test_free, &stats) == 0, "m15 deep reinit");
            r15 = ht_parse_utf8(&doc, deep_buf, dlen1, 1);
            CHECK(r15 != 0, "m15 deep reparse");
            uint8_t *deep_buf2 = (uint8_t *)malloc(16384);
            CHECK(deep_buf2 != NULL, "m15 deep malloc2");
            uint64_t dlen2 = ht_serialize_html_shadow(&doc, 0, deep_buf2, 16383, 1, 1);
            CHECK(dlen2 == dlen1 && memcmp(deep_buf, deep_buf2, (size_t)dlen1) == 0,
                  "m15 deep serialize roundtrip");
            free(deep_buf);
            free(deep_buf2);
            ht_dom_destroy(&doc);
            CHECK(stats.live == 0, "m15 deep roundtrip zero leaks");

            /* 4. Invalid hosts (<table>, <html>) and duplicate shadow root fallback */
            CHECK(ht_dom_init(&doc, test_alloc, test_free, &stats) == 0, "m15 invalid init");
            const char *bad_html =
                "<table id=t><template shadowrootmode=open><b>x</b></template></table>"
                "<div id=dup><template shadowrootmode=open><b>first</b></template>"
                "<template shadowrootmode=closed><i>second</i></template></div>";
            r15 = ht_parse_utf8(&doc, (const uint8_t *)bad_html, strlen(bad_html), 1);
            CHECK(r15 != 0, "m15 invalid parse");
            uint32_t table = ht_dom_get_element_by_id(&doc, 0, (const uint8_t *)"t", 1);
            CHECK(table != 0, "m15 table found");
            CHECK(ht_dom_shadow_root(&doc, table) == 0, "m15 table is not shadow host");
            uint32_t t_tpl = ht_dom_find_element(&doc, table, HT_NS_HTML, tpl_atom15);
            CHECK(t_tpl != 0, "m15 table falls back to template element");
            uint32_t t_tc = ht_dom_template_content(&doc, t_tpl);
            CHECK(t_tc != 0, "m15 table fallback template content");
            tlen15 = ht_dom_text_content(&doc, t_tc, (uint8_t *)tbuf, sizeof tbuf);
            CHECK(eq_bytes(tbuf, tlen15, "x"), "m15 table fallback content");

            uint32_t dup = ht_dom_get_element_by_id(&doc, 0, (const uint8_t *)"dup", 3);
            uint32_t dup_sr = ht_dom_shadow_root(&doc, dup);
            CHECK(dup_sr != 0, "m15 dup first shadow root");
            CHECK(ht_dom_shadow_flags(&doc, dup_sr) == (HT_SHADOW_DECLARATIVE | HT_SHADOW_MODE_OPEN),
                  "m15 dup keeps first open shadow root");
            tlen15 = ht_dom_text_content(&doc, dup_sr, (uint8_t *)tbuf, sizeof tbuf);
            CHECK(eq_bytes(tbuf, tlen15, "first"), "m15 dup first content");
            uint32_t dup_child = ht_dom_first_child_of(&doc, dup);
            CHECK(dup_child != 0 &&
                  ht_dom_node_name_atom(ht_dom_node(&doc, dup_child)) == tpl_atom15 &&
                  ht_dom_next_sibling_of(&doc, dup_child) == 0,
                  "m15 dup falls back to template light child");
            uint32_t dup_tc = ht_dom_template_content(&doc, dup_child);
            CHECK(dup_tc != 0, "m15 dup fallback template content");
            tlen15 = ht_dom_text_content(&doc, dup_tc, (uint8_t *)tbuf, sizeof tbuf);
            CHECK(eq_bytes(tbuf, tlen15, "second"), "m15 dup fallback content");
            ht_dom_destroy(&doc);
            CHECK(stats.live == 0, "m15 invalid zero leaks");

            CHECK(ht_dom_init(&doc, test_alloc, test_free, &stats) == 0, "m15 html host init");
            const char *html_host = "<template shadowrootmode=open><p>h</p></template>";
            r15 = ht_parse_utf8(&doc, (const uint8_t *)html_host, strlen(html_host), 1);
            CHECK(r15 != 0, "m15 html host parse");
            CHECK(ht_dom_shadow_root(&doc, r15) == 0, "m15 <html> root rejects shadow root");
            CHECK(ht_dom_find_element(&doc, r15, HT_NS_HTML, tpl_atom15) != 0,
                  "m15 <html> host falls back to template in head");
            ht_dom_destroy(&doc);
            CHECK(stats.live == 0, "m15 html host zero leaks");

            /* 5. Fragment parsing: default allow_dsd=false vs explicit opt-in */
            CHECK(ht_dom_init(&doc, test_alloc, test_free, &stats) == 0, "m15 frag init");
            ht_parser_t fp;
            const char *frag_tpl = "<template shadowrootmode=open><p>frag</p></template>";
            CHECK(ht_tree_fragment_init(&fp, &doc, HT_NS_HTML, div_atom15, 1) == 0,
                  "m15 frag parser init");
            CHECK(ht_tree_feed(&fp, (const uint8_t *)frag_tpl, strlen(frag_tpl)) == 0,
                  "m15 frag feed");
            ht_tree_end(&fp);
            uint32_t fst;
            do { fst = ht_tree_run(&fp); } while (fst == HT_PARSE_STATUS_NEED_MORE);
            CHECK(fst == HT_PARSE_STATUS_DONE, "m15 frag default done");
            uint32_t froot = ht_tree_root(&fp);
            CHECK(ht_dom_shadow_root(&doc, froot) == 0,
                  "m15 fragment default disables DSD");
            uint32_t fchild = ht_dom_first_child_of(&doc, froot);
            CHECK(fchild != 0 &&
                  ht_dom_node_name_atom(ht_dom_node(&doc, fchild)) == tpl_atom15,
                  "m15 fragment default keeps template element");
            uint32_t ftc = ht_dom_template_content(&doc, fchild);
            CHECK(ftc != 0, "m15 fragment default template content");
            tlen15 = ht_dom_text_content(&doc, ftc, (uint8_t *)tbuf, sizeof tbuf);
            CHECK(eq_bytes(tbuf, tlen15, "frag"), "m15 fragment default content");
            ht_tree_destroy(&fp);

            const char *frag_host =
                "<div id=fh><template shadowrootmode=open><p>frag</p></template></div>";
            CHECK(ht_tree_fragment_init(&fp, &doc, HT_NS_HTML, div_atom15, 1) == 0,
                  "m15 frag allow init");
            ht_tree_set_allow_declarative_shadow_roots(&fp, 1);
            CHECK(ht_tree_feed(&fp, (const uint8_t *)frag_host, strlen(frag_host)) == 0,
                  "m15 frag allow feed");
            ht_tree_end(&fp);
            do { fst = ht_tree_run(&fp); } while (fst == HT_PARSE_STATUS_NEED_MORE);
            CHECK(fst == HT_PARSE_STATUS_DONE, "m15 frag allow done");
            froot = ht_tree_root(&fp);
            uint32_t fh = ht_dom_get_element_by_id(&doc, froot, (const uint8_t *)"fh", 2);
            CHECK(fh != 0, "m15 frag host found");
            uint32_t fhsr = ht_dom_shadow_root(&doc, fh);
            CHECK(fhsr != 0, "m15 fragment allow_dsd attaches shadow root");
            CHECK(ht_dom_shadow_flags(&doc, fhsr) ==
                  (HT_SHADOW_DECLARATIVE | HT_SHADOW_MODE_OPEN),
                  "m15 fragment shadow flags");
            tlen15 = ht_dom_text_content(&doc, fhsr, (uint8_t *)tbuf, sizeof tbuf);
            CHECK(eq_bytes(tbuf, tlen15, "frag"), "m15 fragment shadow content");
            ht_tree_destroy(&fp);

            CHECK(ht_tree_fragment_init(&fp, &doc, HT_NS_HTML, div_atom15, 1) == 0,
                  "m15 frag root init");
            ht_tree_set_allow_declarative_shadow_roots(&fp, 1);
            CHECK(ht_tree_feed(&fp, (const uint8_t *)frag_tpl, strlen(frag_tpl)) == 0,
                  "m15 frag root feed");
            ht_tree_end(&fp);
            do { fst = ht_tree_run(&fp); } while (fst == HT_PARSE_STATUS_NEED_MORE);
            CHECK(fst == HT_PARSE_STATUS_DONE, "m15 frag root done");
            froot = ht_tree_root(&fp);
            CHECK(ht_dom_shadow_root(&doc, froot) == 0,
                  "m15 fragment root element cannot host shadow root");
            uint32_t frc = ht_dom_first_child_of(&doc, froot);
            CHECK(frc != 0 &&
                  ht_dom_node_name_atom(ht_dom_node(&doc, frc)) == tpl_atom15,
                  "m15 fragment root keeps template element");
            ht_tree_destroy(&fp);
            ht_dom_destroy(&doc);
            CHECK(stats.live == 0, "m15 fragment zero leaks");

            /* 6. Clone node: clonable shadow root cloned, non-clonable omitted */
            CHECK(ht_dom_init(&doc, test_alloc, test_free, &stats) == 0, "m15 clone init");
            const char *clone_html =
                "<div id=c1><template shadowrootmode=open shadowrootclonable>"
                "<span>cloneme</span></template><p>l1</p></div>"
                "<div id=c2><template shadowrootmode=open>"
                "<span>noclone</span></template><p>l2</p></div>";
            r15 = ht_parse_utf8(&doc, (const uint8_t *)clone_html, strlen(clone_html), 1);
            CHECK(r15 != 0, "m15 clone parse");
            uint32_t c1 = ht_dom_get_element_by_id(&doc, 0, (const uint8_t *)"c1", 2);
            uint32_t c1sr = ht_dom_shadow_root(&doc, c1);
            CHECK(c1 != 0 && c1sr != 0, "m15 c1 shadow host");
            uint32_t cc1 = ht_dom_clone_node(&doc, c1, 1);
            CHECK(cc1 != 0 && cc1 != c1, "m15 c1 clone");
            uint32_t ccsr = ht_dom_shadow_root(&doc, cc1);
            CHECK(ccsr != 0 && ccsr != c1sr, "m15 clone gets distinct shadow root");
            CHECK(ht_dom_shadow_host(&doc, ccsr) == cc1, "m15 cloned shadow root host");
            CHECK(ht_dom_shadow_flags(&doc, ccsr) == ht_dom_shadow_flags(&doc, c1sr),
                  "m15 cloned shadow root flags");
            tlen15 = ht_dom_text_content(&doc, ccsr, (uint8_t *)tbuf, sizeof tbuf);
            CHECK(eq_bytes(tbuf, tlen15, "cloneme"), "m15 cloned shadow root content");
            tlen15 = ht_dom_text_content(&doc, cc1, (uint8_t *)tbuf, sizeof tbuf);
            CHECK(eq_bytes(tbuf, tlen15, "l1"), "m15 cloned light DOM content");

            uint32_t c2 = ht_dom_get_element_by_id(&doc, 0, (const uint8_t *)"c2", 2);
            uint32_t c2sr = ht_dom_shadow_root(&doc, c2);
            CHECK(c2 != 0 && c2sr != 0, "m15 c2 shadow host");
            uint32_t cc2 = ht_dom_clone_node(&doc, c2, 1);
            CHECK(cc2 != 0 && cc2 != c2, "m15 c2 clone");
            CHECK(ht_dom_shadow_root(&doc, cc2) == 0,
                  "m15 non-clonable shadow root not cloned");
            CHECK(ht_dom_shadow_root(&doc, c2) == c2sr,
                  "m15 original non-clonable shadow root intact");
            tlen15 = ht_dom_text_content(&doc, cc2, (uint8_t *)tbuf, sizeof tbuf);
            CHECK(eq_bytes(tbuf, tlen15, "l2"), "m15 non-clonable clone keeps light DOM");

            /* Manual DOM API: attach_shadow validation + accessors */
            uint32_t t2_atom = ht_dom_intern_atom(&doc, (const uint8_t *)"table", 5);
            uint32_t table2 = ht_dom_create_element(&doc, HT_NS_HTML, t2_atom);
            CHECK(table2 != 0 && ht_dom_attach_shadow(&doc, table2, HT_SHADOW_MODE_OPEN) == 0,
                  "m15 attach_shadow rejects table host");
            uint32_t manual_div = ht_dom_create_element(&doc, HT_NS_HTML, div_atom15);
            CHECK(manual_div != 0, "m15 manual div");
            uint32_t msr = ht_dom_attach_shadow(&doc, manual_div,
                                                HT_SHADOW_MODE_CLOSED | HT_SHADOW_SERIALIZABLE);
            CHECK(msr != 0, "m15 attach_shadow manual");
            CHECK(ht_dom_attach_shadow(&doc, manual_div, HT_SHADOW_MODE_OPEN) == 0,
                  "m15 attach_shadow rejects duplicate");
            CHECK(ht_dom_shadow_root(&doc, manual_div) == msr, "m15 manual shadow_root");
            CHECK(ht_dom_shadow_flags(&doc, msr) ==
                  (HT_SHADOW_MODE_CLOSED | HT_SHADOW_SERIALIZABLE), "m15 manual shadow_flags");
            CHECK(ht_dom_shadow_host(&doc, msr) == manual_div, "m15 manual shadow_host");
            ht_dom_destroy(&doc);
            CHECK(stats.live == 0, "m15 clone zero leaks");

            /* 7. Serialization: include_shadow flag, serializable only, dump_tree guard */
            CHECK(ht_dom_init(&doc, test_alloc, test_free, &stats) == 0, "m15 ser init");
            const char *ser_html =
                "<div id=s1><template shadowrootmode=open shadowrootserializable "
                "shadowrootdelegatesfocus shadowrootslotassignment=manual shadowrootclonable>"
                "<b>sr1</b></template><i>light1</i></div>"
                "<div id=s2><template shadowrootmode=closed><b>sr2</b></template>"
                "<i>light2</i></div>";
            r15 = ht_parse_utf8(&doc, (const uint8_t *)ser_html, strlen(ser_html), 1);
            CHECK(r15 != 0, "m15 ser parse");
            const char *exp_no_shadow =
                "<html><head></head><body><div id=\"s1\"><i>light1</i></div>"
                "<div id=\"s2\"><i>light2</i></div></body></html>";
            const char *exp_shadow =
                "<html><head></head><body><div id=\"s1\">"
                "<template shadowrootmode=\"open\" shadowrootdelegatesfocus=\"\" "
                "shadowrootserializable=\"\" shadowrootslotassignment=\"manual\" "
                "shadowrootclonable=\"\"><b>sr1</b></template><i>light1</i></div>"
                "<div id=\"s2\"><i>light2</i></div></body></html>";
            uint64_t sl15 = ht_serialize_html(&doc, 0, out, sizeof out - 1, 1);
            out[sl15] = 0;
            CHECK(eq_bytes((const char *)out, sl15, exp_no_shadow),
                  "m15 plain serialize_html omits shadow roots");
            sl15 = ht_serialize_html_shadow(&doc, 0, out, sizeof out - 1, 1, 0);
            out[sl15] = 0;
            CHECK(eq_bytes((const char *)out, sl15, exp_no_shadow),
                  "m15 serialize_html_shadow include=0 omits shadow roots");
            sl15 = ht_serialize_html_shadow(&doc, 0, out, sizeof out - 1, 1, 1);
            out[sl15] = 0;
            CHECK(eq_bytes((const char *)out, sl15, exp_shadow),
                  "m15 serialize_html_shadow include=1 emits serializable only");

            uint32_t s1 = ht_dom_get_element_by_id(&doc, 0, (const uint8_t *)"s1", 2);
            uint32_t s2 = ht_dom_get_element_by_id(&doc, 0, (const uint8_t *)"s2", 2);
            sl15 = ht_serialize_html_shadow(&doc, s1, out, sizeof out - 1, 1, 1);
            out[sl15] = 0;
            CHECK(eq_bytes((const char *)out, sl15,
                           "<div id=\"s1\">"
                           "<template shadowrootmode=\"open\" shadowrootdelegatesfocus=\"\" "
                           "shadowrootserializable=\"\" shadowrootslotassignment=\"manual\" "
                           "shadowrootclonable=\"\"><b>sr1</b></template><i>light1</i></div>"),
                  "m15 serialize_node root shadow host");
            sl15 = ht_serialize_html_shadow(&doc, s1, out, sizeof out - 1, 1, 0);
            out[sl15] = 0;
            CHECK(eq_bytes((const char *)out, sl15, "<div id=\"s1\"><i>light1</i></div>"),
                  "m15 serialize_node root host include=0");
            sl15 = ht_serialize_fragment_shadow(&doc, s1, out, sizeof out - 1, 1, 1);
            out[sl15] = 0;
            CHECK(eq_bytes((const char *)out, sl15,
                           "<template shadowrootmode=\"open\" shadowrootdelegatesfocus=\"\" "
                           "shadowrootserializable=\"\" shadowrootslotassignment=\"manual\" "
                           "shadowrootclonable=\"\"><b>sr1</b></template><i>light1</i>"),
                  "m15 serialize_fragment_shadow root host");
            sl15 = ht_serialize_fragment_shadow(&doc, s1, out, sizeof out - 1, 1, 0);
            out[sl15] = 0;
            CHECK(eq_bytes((const char *)out, sl15, "<i>light1</i>"),
                  "m15 serialize_fragment_shadow include=0");
            sl15 = ht_serialize_fragment_shadow(&doc, s2, out, sizeof out - 1, 1, 1);
            out[sl15] = 0;
            CHECK(eq_bytes((const char *)out, sl15, "<i>light2</i>"),
                  "m15 serialize_fragment_shadow non-serializable omitted");

            uint64_t dl15 = ht_dump_tree(&doc, 0, out, sizeof out - 1);
            out[dl15] = 0;
            CHECK(strstr((const char *)out, "content") == NULL &&
                  strstr((const char *)out, "<b>") == NULL,
                  "m15 dump_tree ignores shadow root aux and shadow content");
            ht_dom_destroy(&doc);
            CHECK(stats.live == 0, "m15 serialize zero leaks");
        }

        ht_dom_set_mutation_hooks(&doc, NULL);
        ht_dom_destroy(&doc);
        CHECK(stats.live == 0, "m13a zero leaks");
    }

    /* M15 review regressions: noscript escaping when scripting=0 & include_shadow=1,
     * truthy scripting=2 without leaking shadow flag, and selectedcontent inside DSD. */
    {
        CHECK(ht_dom_init(&doc, test_alloc, test_free, &stats) == 0, "m15 reg init");
        const char *ns_html = "<div id=h><template shadowrootmode=open shadowrootserializable><noscript>a&lt;b</noscript><select><button><selectedcontent></button><option>S</select></template></div>";
        CHECK(ht_parse_utf8(&doc, (const uint8_t *)ns_html, strlen(ns_html), 0) != 0, "m15 reg parse");
        uint64_t n = ht_serialize_html_shadow(&doc, 0, out, sizeof out - 1, 0, 1);
        out[n] = 0;
        CHECK(strstr((const char *)out, "<noscript>a&lt;b</noscript>") != NULL,
              "m15 noscript escapes text when scripting=0, include_shadow=1");
        CHECK(strstr((const char *)out, "<selectedcontent>S</selectedcontent>") != NULL,
              "m15 selectedcontent synced inside declarative shadow root");
        /* Passing scripting=2 to plain ht_serialize_html must NOT leak SER_FLAG_SHADOW_ROOTS */
        n = ht_serialize_html(&doc, 0, out, sizeof out - 1, 2);
        out[n] = 0;
        CHECK(strstr((const char *)out, "shadowrootmode") == NULL,
              "m15 scripting=2 does not leak shadow flag");
        ht_dom_destroy(&doc);
        CHECK(stats.live == 0, "m15 reg zero leaks");
    }

    /* M16: Tokenizer/tree-builder parse errors + live <meta charset> late-switch */
    {
        err_log_t elog;
        uint64_t off = 0;
        uint32_t st = 0, det = 0;

        CHECK(ht_dom_init(&doc, test_alloc, test_free, &stats) == 0, "m16 init");

        /* 1. Tokenizer parse errors */
        tok_scan_errors(&doc, "<div a=1 a=2>", &elog);
        CHECK(has_error(&elog, HT_ERR_DUPLICATE_ATTRIBUTE, &off) && off > 0,
              "m16 tokenizer duplicate attribute");

        tok_scan_errors(&doc, "<!-->", &elog);
        CHECK(has_error(&elog, HT_ERR_ABRUPT_CLOSING_OF_EMPTY_COMMENT, &off) && off > 0,
              "m16 tokenizer abrupt empty comment");

        tok_scan_errors(&doc, "<div a=\"1\"b=\"2\">", &elog);
        CHECK(has_error(&elog, HT_ERR_MISSING_WHITESPACE_BETWEEN_ATTRIBUTES, &off) && off > 0,
              "m16 tokenizer missing whitespace between attributes");

        tok_scan_errors(&doc, "<div a\"b=1>", &elog);
        CHECK(has_error(&elog, HT_ERR_UNEXPECTED_CHARACTER_IN_ATTRIBUTE_NAME, &off) && off > 0,
              "m16 tokenizer unexpected char in attribute name");

        tok_scan_errors(&doc, "<p>&#0;</p>", &elog);
        CHECK(has_error(&elog, HT_ERR_NULL_CHARACTER_REFERENCE, &off) && off > 0,
              "m16 tokenizer null character reference");

        tok_scan_errors(&doc, "<p>&#xD800;</p>", &elog);
        CHECK(has_error(&elog, HT_ERR_SURROGATE_CHARACTER_REFERENCE, &off) && off > 0,
              "m16 tokenizer surrogate character reference");

        tok_scan_errors(&doc, "<p>&#x110000;</p>", &elog);
        CHECK(has_error(&elog, HT_ERR_CHARACTER_REFERENCE_OUTSIDE_UNICODE_RANGE, &off) && off > 0,
              "m16 tokenizer character reference outside unicode range");

        tok_scan_errors(&doc, "<p>&copy</p>", &elog);
        CHECK(has_error(&elog, HT_ERR_MISSING_SEMICOLON_AFTER_CHARACTER_REFERENCE, &off) && off > 0,
              "m16 tokenizer missing semicolon after named charref");

        tok_scan_errors(&doc, "<p>&bogus;</p>", &elog);
        CHECK(has_error(&elog, HT_ERR_UNKNOWN_NAMED_CHARACTER_REFERENCE, &off) && off > 0,
              "m16 tokenizer unknown named character reference");

        tok_scan_errors(&doc, "</p a=1/>", &elog);
        CHECK(has_error(&elog, HT_ERR_END_TAG_WITH_ATTRIBUTES, &off) && off > 0,
              "m16 tokenizer end tag with attributes");
        tok_scan_errors(&doc, "</p a=1 />", &elog);
        CHECK(has_error(&elog, HT_ERR_END_TAG_WITH_TRAILING_SOLIDUS, &off) && off > 0,
              "m16 tokenizer end tag with trailing solidus");

        tok_scan_errors(&doc, "<div", &elog);
        CHECK(has_error(&elog, HT_ERR_EOF_IN_TAG, &off) && off > 0,
              "m16 tokenizer EOF in tag");

        tok_scan_errors(&doc, "<div a=x\"y>", &elog);
        CHECK(has_error(&elog, HT_ERR_UNEXPECTED_CHARACTER_IN_UNQUOTED_ATTRIBUTE_VALUE, &off) && off > 0,
              "m16 tokenizer unexpected char in unquoted attr value");

        ht_dom_destroy(&doc);
        CHECK(stats.live == 0, "m16 tokenizer zero leaks");

        /* 2. Tree-builder parse errors */
        CHECK(ht_dom_init(&doc, test_alloc, test_free, &stats) == 0, "m16 tree init");
        st = tree_scan(&doc, "<p>x</p>", &elog, 0, 0, 0, NULL);
        CHECK(st == HT_PARSE_STATUS_DONE &&
              has_error(&elog, HT_ERR_EXPECTED_DOCTYPE_BUT_GOT_OTHER, &off),
              "m16 missing DOCTYPE error");
        ht_dom_destroy(&doc); CHECK(stats.live == 0, "m16 missing doctype zero leaks");

        CHECK(ht_dom_init(&doc, test_alloc, test_free, &stats) == 0, "m16 tree init 2");
        st = tree_scan(&doc, "<!doctype html><div/>", &elog, 0, 0, 0, NULL);
        CHECK(st == HT_PARSE_STATUS_DONE &&
              has_error(&elog, HT_ERR_NON_VOID_HTML_ELEMENT_START_TAG_WITH_TRAILING_SOLIDUS, &off),
              "m16 non-void self-closing start tag error");
        ht_dom_destroy(&doc); CHECK(stats.live == 0, "m16 selfclosing zero leaks");

        CHECK(ht_dom_init(&doc, test_alloc, test_free, &stats) == 0, "m16 tree init 3");
        st = tree_scan(&doc, "<!doctype html><b><i>1</b>2</i>", &elog, 0, 0, 0, NULL);
        CHECK(st == HT_PARSE_STATUS_DONE &&
              has_error(&elog, HT_ERR_MISNESTED_FORMATTING_ELEMENTS, &off),
              "m16 misnested formatting elements error");
        ht_dom_destroy(&doc); CHECK(stats.live == 0, "m16 misnested zero leaks");

        CHECK(ht_dom_init(&doc, test_alloc, test_free, &stats) == 0, "m16 tree init 4");
        st = tree_scan(&doc, "<!doctype html><table>x</table>", &elog, 0, 0, 0, NULL);
        CHECK(st == HT_PARSE_STATUS_DONE &&
              has_error(&elog, HT_ERR_FOSTER_PARENTING, &off),
              "m16 foster parenting error");
        ht_dom_destroy(&doc); CHECK(stats.live == 0, "m16 foster zero leaks");

        CHECK(ht_dom_init(&doc, test_alloc, test_free, &stats) == 0, "m16 tree init 5");
        st = tree_scan(&doc, "<!doctype html><!doctype html>", &elog, 0, 0, 0, NULL);
        CHECK(st == HT_PARSE_STATUS_DONE &&
              has_error(&elog, HT_ERR_UNEXPECTED_DOCTYPE, &off),
              "m16 unexpected DOCTYPE error");
        ht_dom_destroy(&doc); CHECK(stats.live == 0, "m16 doctype zero leaks");

        CHECK(ht_dom_init(&doc, test_alloc, test_free, &stats) == 0, "m16 tree init 6");
        st = tree_scan(&doc, "<!doctype html><div></span>", &elog, 0, 0, 0, NULL);
        CHECK(st == HT_PARSE_STATUS_DONE &&
              has_error(&elog, HT_ERR_UNEXPECTED_END_TAG, &off),
              "m16 unexpected end tag error");
        st = tree_scan(&doc, "<!doctype html><body><caption>", &elog, 0, 0, 0, NULL);
        CHECK(st == HT_PARSE_STATUS_DONE &&
              has_error(&elog, HT_ERR_UNEXPECTED_START_TAG, &off),
              "m16 unexpected start tag error");
        st = tree_scan(&doc, "<!doctype html><body><body>", &elog, 0, 0, 0, NULL);
        CHECK(st == HT_PARSE_STATUS_DONE &&
              has_error(&elog, HT_ERR_UNEXPECTED_START_TAG, &off),
              "m16 duplicate body unexpected start tag error");
        ht_dom_destroy(&doc); CHECK(stats.live == 0, "m16 unexpected zero leaks");

        /* 3. Live <meta charset> late-switch */
        /* 3.1 tentative windows-1252 + <meta charset=utf-8> -> switch to UTF-8 */
        CHECK(ht_dom_init(&doc, test_alloc, test_free, &stats) == 0, "m16 meta init 1");
        st = tree_scan(&doc, "<!doctype html><meta charset=utf-8>", &elog,
                       1, HT_ENC_WINDOWS_1252, 1, &det);
        CHECK(st == HT_PARSE_STATUS_ENCODING_SWITCH, "m16 meta utf8 switch status");
        CHECK(det == HT_ENC_UTF8, "m16 meta utf8 detected encoding");
        ht_dom_destroy(&doc); CHECK(stats.live == 0, "m16 meta utf8 zero leaks");

        /* 3.2 tentative windows-1252 + http-equiv Content-Type shift_jis */
        CHECK(ht_dom_init(&doc, test_alloc, test_free, &stats) == 0, "m16 meta init 2");
        st = tree_scan(&doc,
                       "<!doctype html><meta http-equiv=\"Content-Type\" "
                       "content=\"text/html; charset=shift_jis\">",
                       &elog, 1, HT_ENC_WINDOWS_1252, 1, &det);
        CHECK(st == HT_PARSE_STATUS_ENCODING_SWITCH, "m16 meta http-equiv switch status");
        CHECK(det == HT_ENC_SHIFT_JIS, "m16 meta http-equiv detected encoding");
        ht_dom_destroy(&doc); CHECK(stats.live == 0, "m16 meta http-equiv zero leaks");

        /* 3.3 utf-16le meta label maps to UTF-8 per WHATWG §13.2.6.4.4 */
        CHECK(ht_dom_init(&doc, test_alloc, test_free, &stats) == 0, "m16 meta init 3");
        st = tree_scan(&doc, "<!doctype html><meta charset=utf-16le>", &elog,
                       1, HT_ENC_WINDOWS_1252, 1, &det);
        CHECK(st == HT_PARSE_STATUS_ENCODING_SWITCH, "m16 meta utf16le switch status");
        CHECK(det == HT_ENC_UTF8, "m16 meta utf16le maps to UTF-8");
        ht_dom_destroy(&doc); CHECK(stats.live == 0, "m16 meta utf16le zero leaks");

        /* 3.4 tentative UTF-8 + <meta charset=utf-8> upgrades to certain without switch */
        CHECK(ht_dom_init(&doc, test_alloc, test_free, &stats) == 0, "m16 meta init 4");
        st = tree_scan(&doc,
                       "<!doctype html><meta charset=utf-8><meta charset=iso-8859-2>",
                       &elog, 1, HT_ENC_UTF8, 1, &det);
        CHECK(st == HT_PARSE_STATUS_DONE, "m16 meta same encoding completes");
        CHECK(det == 0, "m16 meta same encoding no late switch");
        ht_dom_destroy(&doc); CHECK(stats.live == 0, "m16 meta same zero leaks");

        /* 3.5 certain (tentative=0) encoding ignores <meta charset> */
        CHECK(ht_dom_init(&doc, test_alloc, test_free, &stats) == 0, "m16 meta init 5");
        st = tree_scan(&doc, "<!doctype html><meta charset=utf-8>", &elog,
                       1, HT_ENC_WINDOWS_1252, 0, &det);
        CHECK(st == HT_PARSE_STATUS_DONE, "m16 meta certain encoding completes");
        CHECK(det == 0, "m16 meta certain encoding ignored");
        ht_dom_destroy(&doc); CHECK(stats.live == 0, "m16 meta certain zero leaks");

        /* 3.6 M16 review regressions: &#; / &#x; absence-of-digits, </p a=1 b=2> once,
         * </1> invalid first char, and bogus charset= falling back to http-equiv */
        CHECK(ht_dom_init(&doc, test_alloc, test_free, &stats) == 0, "m16 reg init");
        tok_scan_errors(&doc, "&#;&#x;</p a=1 b=2></1>", &elog);
        CHECK(has_error(&elog, HT_ERR_ABSENCE_OF_DIGITS_IN_NUMERIC_CHARACTER_REFERENCE, &off),
              "m16 absence of digits numeric charref");
        CHECK(has_error(&elog, HT_ERR_INVALID_FIRST_CHARACTER_OF_TAG_NAME, &off) && off > 0,
              "m16 </1> invalid first char of tag name");
        size_t end_attr_cnt = 0;
        for (size_t i = 0; i < elog.count; i++) {
            if (elog.codes[i] == HT_ERR_END_TAG_WITH_ATTRIBUTES) end_attr_cnt++;
        }
        CHECK(end_attr_cnt == 1, "m16 </p a=1 b=2> reports END_TAG_WITH_ATTRIBUTES once");
        ht_dom_destroy(&doc); CHECK(stats.live == 0, "m16 reg1 zero leaks");

        CHECK(ht_dom_init(&doc, test_alloc, test_free, &stats) == 0, "m16 reg2 init");
        st = tree_scan(&doc,
                       "<!doctype html><meta charset=\"bogus\" http-equiv=\"content-type\" content=\"text/html; charset=utf-8\">",
                       &elog, 1, HT_ENC_WINDOWS_1252, 1, &det);
        CHECK(st == HT_PARSE_STATUS_ENCODING_SWITCH && det == HT_ENC_UTF8,
              "m16 bogus charset falls back to http-equiv content-type");
        ht_dom_destroy(&doc); CHECK(stats.live == 0, "m16 reg2 zero leaks");
    }

    printf("test_c_api: PASS\n");
    return 0;
}

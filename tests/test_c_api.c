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

int main(void) {
    CHECK(sizeof(ht_node_t) == 32, "sizeof ht_node_t");
    CHECK(sizeof(ht_attr_t) == 16, "sizeof ht_attr_t");
    CHECK(sizeof(ht_token_t) == 88, "sizeof ht_token_t");
    CHECK(sizeof(ht_doc_t) == 168, "sizeof ht_doc_t");
    CHECK(sizeof(ht_tok_t) == 464, "sizeof ht_tok_t");
    CHECK(sizeof(ht_parser_t) == 704, "sizeof ht_parser_t");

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

    printf("test_c_api: PASS\n");
    return 0;
}

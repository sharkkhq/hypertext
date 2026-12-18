/* tests/test_fuzz_stress.c — Streaming differential, deep-nesting, and deterministic fuzz suite.
 * Uses only the public C ABI in include/hypertext.h.
 */
#include "hypertext.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    uint64_t live;
    uint64_t allocs;
    uint64_t live_allocs;
} arena_stats_t;

static void *test_alloc(void *ctx, uint64_t bytes) {
    arena_stats_t *st = (arena_stats_t *)ctx;
    void *p = calloc(1, bytes ? (size_t)bytes : 1);
    if (p && st) {
        st->live += bytes;
        st->allocs++;
        st->live_allocs++;
    }
    return p;
}

static void test_free(void *ctx, void *ptr, uint64_t bytes) {
    arena_stats_t *st = (arena_stats_t *)ctx;
    if (ptr && st) {
        if (st->live >= bytes) st->live -= bytes;
        else st->live = 0;
        if (st->live_allocs > 0) st->live_allocs--;
    }
    free(ptr);
}

static void *xmalloc(size_t n) {
    void *p = malloc(n ? n : 1);
    if (!p) {
        fprintf(stderr, "test_fuzz_stress: out of host memory\n");
        exit(1);
    }
    return p;
}

static int init_doc(ht_doc_t *doc, arena_stats_t *st) {
    memset(doc, 0, sizeof *doc);
    memset(st, 0, sizeof *st);
    return ht_dom_init(doc, test_alloc, test_free, st) == 0;
}

static int check_leaks(arena_stats_t *st, const char *where) {
    if (st->live != 0 || st->live_allocs != 0) {
        fprintf(stderr, "FAIL leak (%s): live=%llu live_allocs=%llu allocs=%llu\n",
                where, (unsigned long long)st->live,
                (unsigned long long)st->live_allocs,
                (unsigned long long)st->allocs);
        return 1;
    }
    return 0;
}

#define REQUIRE(cond, ...) do { \
    if (!(cond)) { \
        fprintf(stderr, "FAIL line %d: ", __LINE__); \
        fprintf(stderr, __VA_ARGS__); \
        fputc('\n', stderr); \
        return 1; \
    } \
} while (0)

typedef struct {
    uint8_t *data;
    uint64_t len;
} bytes_t;

static bytes_t dump_doc(ht_doc_t *doc) {
    bytes_t b;
    uint64_t need = ht_dump_tree(doc, 0, NULL, 0);
    b.len = need;
    b.data = (uint8_t *)xmalloc((size_t)need);
    uint64_t got = ht_dump_tree(doc, 0, b.data, need);
    if (got != need) {
        fprintf(stderr, "test_fuzz_stress: dump length mismatch need=%llu got=%llu\n",
                (unsigned long long)need, (unsigned long long)got);
        exit(1);
    }
    return b;
}

static bytes_t serialize_doc(ht_doc_t *doc, uint32_t scripting) {
    bytes_t b;
    uint64_t need = ht_serialize_html(doc, 0, NULL, 0, scripting);
    b.len = need;
    b.data = (uint8_t *)xmalloc((size_t)need);
    uint64_t got = ht_serialize_html(doc, 0, b.data, need, scripting);
    if (got != need) {
        fprintf(stderr, "test_fuzz_stress: serialize length mismatch need=%llu got=%llu\n",
                (unsigned long long)need, (unsigned long long)got);
        exit(1);
    }
    return b;
}

static void bytes_free(bytes_t *b) {
    free(b->data);
    b->data = NULL;
    b->len = 0;
}

static int contains_bytes(const uint8_t *hay, uint64_t hlen,
                          const char *needle, uint64_t nlen) {
    if (nlen == 0) return 1;
    if (nlen > hlen) return 0;
    for (uint64_t i = 0; i + nlen <= hlen; i++) {
        if (memcmp(hay + i, needle, (size_t)nlen) == 0) return 1;
    }
    return 0;
}

static uint64_t count_bytes(const uint8_t *hay, uint64_t hlen,
                            const char *needle, uint64_t nlen) {
    uint64_t count = 0;
    if (nlen == 0 || nlen > hlen) return 0;
    for (uint64_t i = 0; i + nlen <= hlen; i++) {
        if (memcmp(hay + i, needle, (size_t)nlen) == 0) count++;
    }
    return count;
}

/* ------------------------------------------------------------------------- */
/* Suite 1: streaming differential equivalence                                */
/* ------------------------------------------------------------------------- */

#define DOC(label, literal) { label, (const uint8_t *)(literal), (uint64_t)(sizeof(literal) - 1) }

static const struct {
    const char *name;
    const uint8_t *data;
    uint64_t len;
} nasty_docs[] = {
    DOC("entities", "&notit;&notin;&#x1F600;&#0;&not;&amp;&#x80;&#xD800;&#x110000;"),
    DOC("crlf_lone_cr", "a\r\nb\rc\r\n\r\nd"),
    DOC("script_double_escaped", "<script><!--<script></script>--></script>"),
    DOC("textarea_crlf", "<textarea>\r\nhello</textarea>"),
    DOC("pre_leading_lf", "<pre>\nline</pre>"),
    DOC("svg_linear_gradient_foreign", "<svg><linearGradient id=g></linearGradient><foreignObject><div>x</div></foreignObject></svg>"),
    DOC("mathml_annotation_xml", "<math><annotation-xml encoding=\"text/html\"><p>x</p></annotation-xml></math>"),
    DOC("svg_cdata", "<svg><![CDATA[hello <b>&amp;]]></svg>"),
    DOC("pi_nul", "<?xml-stylesheet a\0b?>"),
    DOC("bogus_comments", "<!--><p>x</p><!---><!--bogus-->"),
    DOC("attr_quoting", "<div a=1 b='2' c=\"3\" d=4/>x</div>"),
    DOC("foster_parenting", "<table>a<b>c<tr><td>d</td></tr></table>"),
    DOC("adoption_agency", "<b><i>1</b>2</i>"),
    DOC("noahs_ark", "<b><b><b><b>x<p>y"),
    DOC("template_in_table", "<template><tr><td>t</td></tr></template>"),
    DOC("selectedcontent", "<select><button><selectedcontent></button><option>A<option selected>B</select>"),
    DOC("nul_data", "a\0b<p>c\0d</p>"),
    DOC("nul_rcdata", "<textarea>a\0b</textarea>"),
    DOC("nul_rawtext", "<style>a\0b</style>"),
    DOC("nul_script", "<script>a\0b</script>"),
    DOC("nul_attr", "<div a=\"x\0y\" b=z\0q>t</div>"),
    DOC("nul_comment", "<!--x\0y-->"),
    DOC("quirks_doctype", "<!DOCTYPE html PUBLIC \"-//W3C//DTD HTML 4.01 Transitional//EN\">"),
    DOC("plaintext", "<plaintext>a<b>\r\nc"),
    DOC("table_form_nesting", "<table><form><input><tr><td>x"),
    DOC("title_textarea_entities", "<title>T&amp;X</title><textarea>&amp;</textarea>"),
    DOC("utf8_multibyte", "h\xC3\xA9llo \xF0\x9F\x98\x80 <p title=\"\xC3\xA9\">\xE6\x97\xA5\xE6\x9C\xAC\xE8\xAA\x9E</p>"),
    DOC("script_escaped_partial", "<script><!--<script x>--></script>y"),
    DOC("select_optgroup", "<select><option>1<optgroup label=g><option>2</select>"),
    DOC("cdata_outside_pi", "<![CDATA[x]]><!foo><?pi data?>"),
    DOC("svg_self_closing", "<svg><path d=M0/><circle /></svg><br/>"),
    DOC("comment_edges", "<!--a--!><!-- -- --><div/>"),
    DOC("misnested_blocks_formatting", "<a><p><b>x</a>y</b></p>"),
    DOC("raw_high_bytes", "raw\x80\xFF<p>z</p>"),
    DOC("empty", ""),
    DOC("cr_and_null_mix", "<p a='\r\0'>\r\0</p>")
};

static int parse_stream(ht_doc_t *doc, const uint8_t *data, uint64_t len,
                        uint64_t chunk, uint32_t scripting) {
    ht_parser_t p;
    memset(&p, 0, sizeof p);
    if (ht_tree_init(&p, doc, scripting) != 0) return 0;

    uint64_t i = 0;
    while (i < len) {
        uint64_t n = chunk;
        if (n > len - i) n = len - i;
        if (ht_tree_feed(&p, data + i, n) != 0) {
            ht_tree_destroy(&p);
            return 0;
        }
        uint32_t st = ht_tree_run(&p);
        if (st == HT_PARSE_STATUS_OOM || st == HT_PARSE_STATUS_SCRIPT) {
            ht_tree_destroy(&p);
            return 0;
        }
        i += n;
    }
    ht_tree_end(&p);
    uint32_t st;
    uint64_t guard = 0;
    do {
        st = ht_tree_run(&p);
        if (st == HT_PARSE_STATUS_OOM || st == HT_PARSE_STATUS_SCRIPT) {
            ht_tree_destroy(&p);
            return 0;
        }
        guard++;
    } while (st == HT_PARSE_STATUS_NEED_MORE && guard < 10000000ULL);
    if (st != HT_PARSE_STATUS_DONE) {
        ht_tree_destroy(&p);
        return 0;
    }
    if (ht_tree_root(&p) == 0) {
        ht_tree_destroy(&p);
        return 0;
    }
    ht_tree_destroy(&p);
    return 1;
}

static int run_streaming_differential(void) {
    const uint32_t scripting = 1;
    const uint64_t chunk_sizes[3] = { 1, 3, 13 };
    const char *mode_names[3] = { "1-byte", "3-byte", "13-byte" };
    size_t ndocs = sizeof nasty_docs / sizeof nasty_docs[0];

    for (size_t di = 0; di < ndocs; di++) {
        const uint8_t *data = nasty_docs[di].data;
        uint64_t len = nasty_docs[di].len;

        ht_doc_t base_doc;
        arena_stats_t base_stats;
        REQUIRE(init_doc(&base_doc, &base_stats), "dom_init base '%s'", nasty_docs[di].name);
        uint32_t base_root = ht_parse_utf8(&base_doc, data, len, scripting);
        REQUIRE(base_root != 0, "ht_parse_utf8 failed '%s'", nasty_docs[di].name);
        bytes_t base = dump_doc(&base_doc);
        ht_dom_destroy(&base_doc);
        REQUIRE(!check_leaks(&base_stats, nasty_docs[di].name), "base leak '%s'", nasty_docs[di].name);

        for (int mi = 0; mi < 3; mi++) {
            ht_doc_t doc;
            arena_stats_t stats;
            REQUIRE(init_doc(&doc, &stats), "dom_init stream '%s'", nasty_docs[di].name);
            REQUIRE(parse_stream(&doc, data, len, chunk_sizes[mi], scripting),
                    "stream parse failed '%s' mode %s", nasty_docs[di].name, mode_names[mi]);
            bytes_t got = dump_doc(&doc);
            ht_dom_destroy(&doc);
            int leaked = check_leaks(&stats, nasty_docs[di].name);
            if (got.len != base.len || (base.len && memcmp(got.data, base.data, (size_t)base.len) != 0)) {
                uint64_t diff_at = 0;
                uint64_t minlen = got.len < base.len ? got.len : base.len;
                while (diff_at < minlen && got.data[diff_at] == base.data[diff_at]) diff_at++;
                fprintf(stderr, "FAIL differential '%s' mode %s: base_len=%llu got_len=%llu diff_at=%llu\n",
                        nasty_docs[di].name, mode_names[mi],
                        (unsigned long long)base.len, (unsigned long long)got.len,
                        (unsigned long long)diff_at);
                bytes_free(&got);
                bytes_free(&base);
                return 1;
            }
            bytes_free(&got);
            if (leaked) {
                bytes_free(&base);
                return 1;
            }
        }
        bytes_free(&base);
    }
    printf("STREAMING_DIFF_OK docs=%zu modes=4\n", ndocs);
    return 0;
}

/* ------------------------------------------------------------------------- */
/* Suite 2: deep-nesting stack safety                                         */
/* ------------------------------------------------------------------------- */

static int run_deep_nesting(void) {
    /* 10,000 nested <div> elements. */
    {
        const uint32_t N = 10000;
        const char *open_div = "<div>";
        const char *close_div = "</div>";
        const char *payload = "deep";
        uint64_t in_len = (uint64_t)N * 5 + 4 + (uint64_t)N * 6;
        uint8_t *in = (uint8_t *)xmalloc((size_t)in_len);
        uint64_t pos = 0;
        for (uint32_t i = 0; i < N; i++) { memcpy(in + pos, open_div, 5); pos += 5; }
        memcpy(in + pos, payload, 4); pos += 4;
        for (uint32_t i = 0; i < N; i++) { memcpy(in + pos, close_div, 6); pos += 6; }
        REQUIRE(pos == in_len, "deep div input len");

        ht_doc_t doc;
        arena_stats_t stats;
        REQUIRE(init_doc(&doc, &stats), "deep div dom_init");
        uint32_t root = ht_parse_utf8(&doc, in, in_len, 1);
        REQUIRE(root != 0, "deep div parse");
        free(in);

        const char *prefix = "<html><head></head><body>";
        const char *suffix = "</body></html>";
        uint64_t expected_len = in_len + 25 + 14;
        uint64_t need = ht_serialize_html(&doc, 0, NULL, 0, 1);
        REQUIRE(need == expected_len, "deep div serialize len need=%llu exp=%llu",
                (unsigned long long)need, (unsigned long long)expected_len);
        bytes_t ser;
        ser.len = need;
        ser.data = (uint8_t *)xmalloc((size_t)need);
        uint64_t got = ht_serialize_html(&doc, 0, ser.data, need, 1);
        REQUIRE(got == expected_len, "deep div serialize got=%llu exp=%llu",
                (unsigned long long)got, (unsigned long long)expected_len);
        REQUIRE(memcmp(ser.data, prefix, 25) == 0, "deep div prefix");
        uint64_t payload_pos = 25 + (uint64_t)N * 5;
        REQUIRE(memcmp(ser.data + payload_pos, payload, 4) == 0, "deep div payload");
        REQUIRE(memcmp(ser.data + payload_pos + 4 + (uint64_t)N * 6, suffix, 14) == 0,
                "deep div suffix");

        bytes_t dump = dump_doc(&doc);
        REQUIRE(dump.len > 0, "deep div dump non-empty");
        REQUIRE(contains_bytes(dump.data, dump.len, "\"deep\"", 6), "deep div dump payload");
        REQUIRE(contains_bytes(dump.data, dump.len, "<div>", 5), "deep div dump tag");

        bytes_free(&ser);
        bytes_free(&dump);
        ht_dom_destroy(&doc);
        REQUIRE(!check_leaks(&stats, "deep div"), "deep div leaks");
    }

    /* 2,000 nested <b> formatting elements (AAA / AFE stress). */
    {
        const uint32_t N = 2000;
        uint64_t in_len = (uint64_t)N * 3 + 4 + (uint64_t)N * 4;
        uint8_t *in = (uint8_t *)xmalloc((size_t)in_len);
        uint64_t pos = 0;
        for (uint32_t i = 0; i < N; i++) { memcpy(in + pos, "<b>", 3); pos += 3; }
        memcpy(in + pos, "text", 4); pos += 4;
        for (uint32_t i = 0; i < N; i++) { memcpy(in + pos, "</b>", 4); pos += 4; }
        REQUIRE(pos == in_len, "deep b input len");

        ht_doc_t doc;
        arena_stats_t stats;
        REQUIRE(init_doc(&doc, &stats), "deep b dom_init");
        uint32_t root = ht_parse_utf8(&doc, in, in_len, 1);
        REQUIRE(root != 0, "deep b parse");
        free(in);

        bytes_t ser = serialize_doc(&doc, 1);
        REQUIRE(ser.len > 0, "deep b serialize non-empty");
        REQUIRE(contains_bytes(ser.data, ser.len, "text", 4), "deep b serialize text");
        bytes_t dump = dump_doc(&doc);
        REQUIRE(dump.len > 0, "deep b dump non-empty");
        REQUIRE(contains_bytes(dump.data, dump.len, "\"text\"", 6), "deep b dump text");

        bytes_free(&ser);
        bytes_free(&dump);
        ht_dom_destroy(&doc);
        REQUIRE(!check_leaks(&stats, "deep b"), "deep b leaks");
    }

    /* 500 nested <template> elements. */
    {
        const uint32_t N = 500;
        uint64_t in_len = (uint64_t)N * 10 + 1 + (uint64_t)N * 11;
        uint8_t *in = (uint8_t *)xmalloc((size_t)in_len);
        uint64_t pos = 0;
        for (uint32_t i = 0; i < N; i++) { memcpy(in + pos, "<template>", 10); pos += 10; }
        memcpy(in + pos, "x", 1); pos += 1;
        for (uint32_t i = 0; i < N; i++) { memcpy(in + pos, "</template>", 11); pos += 11; }
        REQUIRE(pos == in_len, "deep template input len");

        ht_doc_t doc;
        arena_stats_t stats;
        REQUIRE(init_doc(&doc, &stats), "deep template dom_init");
        uint32_t root = ht_parse_utf8(&doc, in, in_len, 1);
        REQUIRE(root != 0, "deep template parse");
        free(in);

        bytes_t ser = serialize_doc(&doc, 1);
        REQUIRE(ser.len == in_len + 39, "deep template serialize len got=%llu exp=%llu",
                (unsigned long long)ser.len, (unsigned long long)(in_len + 39));
        REQUIRE(count_bytes(ser.data, ser.len, "<template>", 10) == N, "deep template open count");
        REQUIRE(count_bytes(ser.data, ser.len, "</template>", 11) == N, "deep template close count");

        bytes_t dump = dump_doc(&doc);
        REQUIRE(dump.len > 0, "deep template dump non-empty");
        REQUIRE(count_bytes(dump.data, dump.len, "content\n", 8) == N, "deep template content count");
        REQUIRE(contains_bytes(dump.data, dump.len, "\"x\"", 3), "deep template dump text");

        bytes_free(&ser);
        bytes_free(&dump);
        ht_dom_destroy(&doc);
        REQUIRE(!check_leaks(&stats, "deep template"), "deep template leaks");
    }

    printf("DEEP_NESTING_OK div=10000 b=2000 template=500\n");
    return 0;
}

/* ------------------------------------------------------------------------- */
/* Suite 3: deterministic PRNG malformed HTML & encoding fuzzer               */
/* ------------------------------------------------------------------------- */

static uint64_t splitmix64(uint64_t *state) {
    uint64_t z = (*state += 0x9E3779B97F4A7C15ULL);
    z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ULL;
    z = (z ^ (z >> 27)) * 0x94D049BB133111EBULL;
    return z ^ (z >> 31);
}

static uint64_t rotl64(uint64_t x, int k) {
    return (x << k) | (x >> (64 - k));
}

typedef struct {
    uint64_t s[4];
} xoshiro256ss_t;

static void rng_seed(xoshiro256ss_t *rng, uint64_t seed) {
    uint64_t sm = seed;
    for (int i = 0; i < 4; i++) rng->s[i] = splitmix64(&sm);
}

static uint64_t rng_next(xoshiro256ss_t *rng) {
    uint64_t *s = rng->s;
    uint64_t result = rotl64(s[1] * 5, 7) * 9;
    uint64_t t = s[1] << 17;
    s[2] ^= s[0];
    s[3] ^= s[1];
    s[1] ^= s[2];
    s[0] ^= s[3];
    s[2] ^= t;
    s[3] = rotl64(s[3], 45);
    return result;
}

static uint64_t fnv1a_update(uint64_t h, const uint8_t *p, uint64_t len) {
    for (uint64_t i = 0; i < len; i++) {
        h ^= (uint64_t)p[i];
        h *= 0x100000001B3ULL;
    }
    return h;
}

static uint64_t fnv1a_u64(uint64_t h, uint64_t v) {
    uint8_t b[8];
    for (int i = 0; i < 8; i++) b[i] = (uint8_t)(v >> (8 * i));
    return fnv1a_update(h, b, 8);
}

static const struct {
    const char *s;
    uint32_t len;
} fuzz_tokens[] = {
    { "<", 1 }, { "</", 2 }, { ">", 1 }, { "/>", 2 },
    { "<!--", 4 }, { "-->", 3 }, { "<!DOCTYPE", 9 }, { "<?", 2 }, { "?>", 2 },
    { "<![CDATA[", 9 }, { "]]>", 3 }, { "&amp;", 5 }, { "&#", 2 },
    { "<script>", 8 }, { "</script>", 9 }, { "<svg>", 5 }, { "<math>", 6 },
    { "<table>", 7 }, { "<tr>", 4 }, { "<td>", 4 }, { "<template>", 10 },
    { "</template>", 11 }, { "<select>", 8 }, { "</select>", 9 },
    { "<selectedcontent>", 17 }, { "<option>", 8 }, { "<b>", 3 }, { "</b>", 4 },
    { "<i>", 3 }, { "</i>", 4 }, { "<p>", 3 }, { "</p>", 4 }, { "<div>", 5 },
    { "</div>", 6 }, { "\"", 1 }, { "'", 1 }, { "=", 1 }, { "\r", 1 }, { "\n", 1 },
    { "\0", 1 }, { " ", 1 }, { "&notit;", 7 }, { "&#x1F600;", 9 }, { "</", 2 }
};

static int run_prng_fuzz(void) {
    static const uint32_t encs[] = {
        HT_ENC_UTF8, HT_ENC_WINDOWS_1252, HT_ENC_UTF16LE, HT_ENC_GB18030,
        HT_ENC_BIG5, HT_ENC_EUC_JP, HT_ENC_SHIFT_JIS, HT_ENC_ISO_2022_JP,
        HT_ENC_EUC_KR, HT_ENC_REPLACEMENT
    };
    const size_t nencs = sizeof encs / sizeof encs[0];
    const size_t ntoks = sizeof fuzz_tokens / sizeof fuzz_tokens[0];
    const int iterations = 2000;
    xoshiro256ss_t rng;
    rng_seed(&rng, 0x4859504552544558ULL);
    uint64_t hash = 0xCBF29CE484222325ULL;
    uint8_t buf[16384];

    for (int iter = 0; iter < iterations; iter++) {
        size_t len = 0;
        uint64_t nparts = 1 + (rng_next(&rng) % 120);
        for (uint64_t pi = 0; pi < nparts; pi++) {
            uint64_t r = rng_next(&rng) % 100;
            if (r < 78) {
                const size_t ti = (size_t)(rng_next(&rng) % ntoks);
                uint32_t tl = fuzz_tokens[ti].len;
                if (len + tl > sizeof buf) break;
                memcpy(buf + len, fuzz_tokens[ti].s, tl);
                len += tl;
            } else if (r < 90) {
                uint64_t k = 1 + (rng_next(&rng) % 4);
                for (uint64_t j = 0; j < k && len < sizeof buf; j++) {
                    buf[len++] = (uint8_t)(0x80 + (rng_next(&rng) % 0x80));
                }
            } else if (r < 96) {
                uint64_t k = 1 + (rng_next(&rng) % 4);
                for (uint64_t j = 0; j < k && len < sizeof buf; j++) {
                    buf[len++] = (uint8_t)(0x20 + (rng_next(&rng) % 0x5F));
                }
            } else {
                if (len < sizeof buf) buf[len++] = (uint8_t)(rng_next(&rng) & 0xFF);
            }
        }

        uint32_t enc = encs[rng_next(&rng) % nencs];
        uint32_t scripting = (uint32_t)(rng_next(&rng) & 1);

        ht_doc_t doc;
        arena_stats_t stats;
        REQUIRE(init_doc(&doc, &stats), "fuzz iter %d dom_init", iter);
        uint32_t root = ht_parse_html(&doc, buf, (uint64_t)len, enc, scripting);
        if (root == 0) {
            fprintf(stderr, "FAIL fuzz iter %d parse failed enc=%u len=%zu\n", iter, enc, len);
            return 1;
        }
        bytes_t ser = serialize_doc(&doc, scripting);
        bytes_t dump = dump_doc(&doc);
        REQUIRE(ser.len > 0, "fuzz iter %d empty serialize", iter);
        REQUIRE(dump.len > 0, "fuzz iter %d empty dump", iter);

        hash = fnv1a_u64(hash, (uint64_t)ser.len);
        hash = fnv1a_update(hash, ser.data, ser.len);
        hash = fnv1a_u64(hash, (uint64_t)dump.len);
        hash = fnv1a_update(hash, dump.data, dump.len);

        bytes_free(&ser);
        bytes_free(&dump);
        ht_dom_destroy(&doc);
        if (stats.live != 0 || stats.live_allocs != 0) {
            fprintf(stderr, "FAIL fuzz iter %d leak: live=%llu live_allocs=%llu allocs=%llu\n",
                    iter, (unsigned long long)stats.live,
                    (unsigned long long)stats.live_allocs,
                    (unsigned long long)stats.allocs);
            return 1;
        }
    }

    printf("FUZZ_HASH=%016llx\n", (unsigned long long)hash);
    printf("FUZZ_ITERS=%d\n", iterations);
    return 0;
}

int main(void) {
    if (run_streaming_differential() != 0) return 1;
    if (run_deep_nesting() != 0) return 1;
    if (run_prng_fuzz() != 0) return 1;
    printf("ALL_FUZZ_STRESS_PASSED\n");
    return 0;
}

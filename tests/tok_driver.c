// tests/tok_driver.c — C test driver for Hypertext tokenizer (links with ht_test.o)
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct { uint64_t a, b; } Pair;

typedef struct {
    uint32_t kind;
    uint32_t self_closing;
    uint32_t name_atom;
    uint32_t _pad0;
    void *attrs_ptr;
    uint32_t attrs_count;
    uint32_t has_name;
    uint32_t has_pub;
    uint32_t has_sys;
    uint32_t force_quirks;
    uint32_t name_off;
    uint32_t name_len;
    uint32_t pub_off;
    uint32_t pub_len;
    uint32_t sys_off;
    uint32_t sys_len;
    uint32_t target_off;
    uint32_t target_len;
    uint32_t data_off;
    uint32_t data_len;
} Token;

typedef struct {
    uint16_t name_atom;
    uint16_t ns;
    uint32_t val_off;
    uint32_t val_len;
    uint32_t extra;
} Attr;

enum {
    TOK_EOF = 0,
    TOK_START_TAG = 1,
    TOK_END_TAG = 2,
    TOK_COMMENT = 3,
    TOK_DOCTYPE = 4,
    TOK_CHARACTER = 5,
    TOK_PROCESSING_INSTRUCTION = 6,
};

extern uint32_t ht_dom_init(void *doc, uint64_t alloc_fn, uint64_t free_fn, uint64_t ctx);
extern void ht_dom_reset(void *doc);
extern void *ht_dom_node(void *doc, uint32_t id);
extern Pair ht_dom_atom_str(void *doc, uint32_t atom);
extern uint32_t ht_dom_intern_atom(void *doc, const uint8_t *ptr, uint64_t len);
extern uint8_t *ht_dom_str_ptr(void *doc, uint32_t off);
extern uint32_t ht_tok_init(void *tok, void *doc);
extern void ht_tok_destroy(void *tok);
extern uint32_t ht_tok_feed(void *tok, const uint8_t *src, uint64_t len);
extern void ht_tok_end(void *tok);
extern void ht_tok_set_state(void *tok, uint32_t st);
extern void ht_tok_set_last_start(void *tok, uint32_t atom);
extern uint32_t ht_tok_next(void *tok, Token *out);

static uint64_t c_alloc(uint64_t ctx, uint64_t bytes) {
    (void)ctx;
    return (uint64_t)calloc(1, bytes ? (size_t)bytes : 1);
}
static uint64_t c_free(uint64_t ctx, uint64_t ptr, uint64_t bytes) {
    (void)ctx; (void)bytes;
    free((void *)(uintptr_t)ptr);
    return 0;
}

static void die(const char *m) {
    fprintf(stderr, "tok_driver: %s\n", m);
    exit(2);
}

static int read_u32(FILE *f, uint32_t *out) {
    unsigned char b[4];
    if (fread(b, 1, 4, f) != 4) return 0;
    *out = (uint32_t)b[0] | ((uint32_t)b[1] << 8) | ((uint32_t)b[2] << 16) | ((uint32_t)b[3] << 24);
    return 1;
}

static void write_u32(FILE *f, uint32_t v) {
    unsigned char b[4] = { (unsigned char)(v & 0xFF), (unsigned char)((v >> 8) & 0xFF),
                           (unsigned char)((v >> 16) & 0xFF), (unsigned char)((v >> 24) & 0xFF) };
    fwrite(b, 1, 4, f);
}

typedef struct {
    uint8_t *data;
    size_t len, cap;
} Buf;

static void buf_need(Buf *b, size_t extra) {
    if (b->len + extra <= b->cap) return;
    size_t nc = b->cap ? b->cap * 2 : 4096;
    while (nc < b->len + extra) nc *= 2;
    b->data = (uint8_t *)realloc(b->data, nc);
    if (!b->data) die("oom");
    b->cap = nc;
}
static void buf_u32(Buf *b, uint32_t v) {
    buf_need(b, 4);
    b->data[b->len++] = (uint8_t)(v & 0xFF);
    b->data[b->len++] = (uint8_t)((v >> 8) & 0xFF);
    b->data[b->len++] = (uint8_t)((v >> 16) & 0xFF);
    b->data[b->len++] = (uint8_t)((v >> 24) & 0xFF);
}
static void buf_bytes(Buf *b, const uint8_t *p, size_t n) {
    if (n == 0) return;
    buf_need(b, n);
    memcpy(b->data + b->len, p, n);
    b->len += n;
}
static void buf_str(Buf *b, const uint8_t *p, size_t n) {
    buf_u32(b, (uint32_t)n);
    buf_bytes(b, p, n);
}

static void emit_attr_str(Buf *out, void *doc, uint32_t off, uint32_t len) {
    if (len == 0) { buf_str(out, NULL, 0); return; }
    uint8_t *p = ht_dom_str_ptr(doc, off);
    buf_str(out, p, len);
}

static void emit_atom(Buf *out, void *doc, uint32_t atom) {
    Pair r = ht_dom_atom_str(doc, atom);
    buf_str(out, (const uint8_t *)(uintptr_t)r.a, (size_t)r.b);
}

int main(void) {
    uint8_t *doc_mem = (uint8_t *)calloc(1, 1024);
    uint8_t *tok_mem = (uint8_t *)calloc(1, 1024);
    if (!doc_mem || !tok_mem) die("oom");

    for (;;) {
        uint32_t total_len;
        if (!read_u32(stdin, &total_len)) break;
        if (total_len == 0xFFFFFFFFu) break;
        uint8_t *req = (uint8_t *)malloc(total_len ? total_len : 1);
        if (!req) die("oom");
        if (total_len && fread(req, 1, total_len, stdin) != total_len) die("short read");
        size_t rp = 0;
        #define RD32(v) do { if (rp + 4 > total_len) die("bad req"); (v) = (uint32_t)req[rp] | ((uint32_t)req[rp+1]<<8) | ((uint32_t)req[rp+2]<<16) | ((uint32_t)req[rp+3]<<24); rp += 4; } while (0)
        uint32_t init_state; RD32(init_state);
        uint32_t last_len; RD32(last_len);
        const uint8_t *last_ptr = req + rp; rp += last_len;
        uint32_t input_len; RD32(input_len);
        const uint8_t *input_ptr = req + rp; rp += input_len;
        if (rp > total_len) die("req overflow");

        if (ht_dom_init(doc_mem, (uint64_t)(uintptr_t)&c_alloc, (uint64_t)(uintptr_t)&c_free, 0) != 0)
            die("dom_init");
        ht_tok_init(tok_mem, doc_mem);
        ht_tok_set_state(tok_mem, init_state);
        if (last_len > 0) {
            uint32_t atom = ht_dom_intern_atom(doc_mem, last_ptr, last_len);
            ht_tok_set_last_start(tok_mem, atom);
        }
        ht_tok_feed(tok_mem, input_ptr, input_len);
        ht_tok_end(tok_mem);

        Buf out = {0};
        uint32_t token_count = 0;
        Token tk;
        for (;;) {
            memset(&tk, 0, sizeof(tk));
            uint32_t st = ht_tok_next(tok_mem, &tk);
            if (st == 0) break;
            if (st == 2) die("tok oom");
            token_count++;
            buf_u32(&out, tk.kind);
            if (tk.kind == TOK_START_TAG || tk.kind == TOK_END_TAG) {
                buf_u32(&out, tk.self_closing);
                emit_atom(&out, doc_mem, tk.name_atom);
                if (tk.kind == TOK_START_TAG) {
                    buf_u32(&out, tk.attrs_count);
                    Attr *attrs = (Attr *)(uintptr_t)tk.attrs_ptr;
                    for (uint32_t i = 0; i < tk.attrs_count; i++) {
                        emit_atom(&out, doc_mem, attrs[i].name_atom);
                        emit_attr_str(&out, doc_mem, attrs[i].val_off, attrs[i].val_len);
                    }
                } else {
                    buf_u32(&out, 0);
                }
            } else if (tk.kind == TOK_COMMENT) {
                emit_attr_str(&out, doc_mem, tk.data_off, tk.data_len);
            } else if (tk.kind == TOK_CHARACTER) {
                emit_attr_str(&out, doc_mem, tk.data_off, tk.data_len);
            } else if (tk.kind == TOK_DOCTYPE) {
                buf_u32(&out, tk.has_name);
                if (tk.has_name) emit_attr_str(&out, doc_mem, tk.name_off, tk.name_len);
                buf_u32(&out, tk.has_pub);
                if (tk.has_pub) emit_attr_str(&out, doc_mem, tk.pub_off, tk.pub_len);
                buf_u32(&out, tk.has_sys);
                if (tk.has_sys) emit_attr_str(&out, doc_mem, tk.sys_off, tk.sys_len);
                buf_u32(&out, tk.force_quirks);
            } else if (tk.kind == TOK_PROCESSING_INSTRUCTION) {
                emit_attr_str(&out, doc_mem, tk.target_off, tk.target_len);
                emit_attr_str(&out, doc_mem, tk.data_off, tk.data_len);
            } else if (tk.kind == TOK_EOF) {
                // nothing extra
            } else {
                die("bad token kind");
            }
            if (tk.kind == TOK_EOF) break;
        }
        ht_tok_destroy(tok_mem);
        ht_dom_reset(doc_mem);
        free(req);

        write_u32(stdout, token_count);
        write_u32(stdout, (uint32_t)out.len);
        if (out.len) fwrite(out.data, 1, out.len, stdout);
        fflush(stdout);
        free(out.data);
        #undef RD32
    }
    free(doc_mem);
    free(tok_mem);
    return 0;
}

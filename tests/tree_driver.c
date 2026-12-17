// tests/tree_driver.c — C test driver for Hypertext tree builder (links with ht_test.o)
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct { uint64_t a, b; } Pair;

typedef struct {
    uint16_t kind_flags;
    uint16_t local_name;
    uint32_t parent;
    uint32_t first_child;
    uint32_t prev_sib;
    uint32_t next_sib;
    uint32_t payload_a;
    uint32_t payload_b;
    uint32_t aux;
} DomNode;

typedef struct {
    uint16_t name_atom;
    uint16_t ns;
    uint32_t val_off;
    uint32_t val_len;
    uint32_t extra;
} Attr;

extern uint32_t ht_dom_init(void *doc, uint64_t alloc_fn, uint64_t free_fn, uint64_t ctx);
extern void ht_dom_reset(void *doc);
extern DomNode *ht_dom_node(void *doc, uint32_t id);
extern Pair ht_dom_atom_str(void *doc, uint32_t atom);
extern uint32_t ht_dom_intern_atom(void *doc, const uint8_t *ptr, uint64_t len);
extern uint8_t *ht_dom_str_ptr(void *doc, uint32_t off);
extern Attr *ht_dom_attr_at(void *doc, uint32_t el_id, uint32_t i);
extern uint32_t ht_dom_template_content(void *doc, uint32_t el_id);
extern uint32_t *ht_dom_doctype_extra(void *doc, uint32_t id);
extern uint32_t ht_tree_init(void *p, void *doc, uint32_t scripting);
extern void ht_tree_destroy(void *p);
extern uint32_t ht_tree_feed(void *p, const uint8_t *src, uint64_t len);
extern void ht_tree_end(void *p);
extern uint32_t ht_tree_run(void *p);
extern uint32_t ht_tree_fragment_init(void *p, void *doc, uint32_t context_ns, uint32_t context_atom, uint32_t scripting);
extern uint32_t ht_tree_root(void *p);

static uint64_t c_alloc(uint64_t ctx, uint64_t bytes) {
    (void)ctx;
    return (uint64_t)calloc(1, bytes ? (size_t)bytes : 1);
}
static uint64_t c_free(uint64_t ctx, uint64_t ptr, uint64_t bytes) {
    (void)ctx; (void)bytes;
    free((void *)(uintptr_t)ptr);
    return 0;
}
static void die(const char *m) { fprintf(stderr, "tree_driver: %s\n", m); exit(2); }

typedef struct { uint8_t *data; size_t len, cap; } Buf;
static void buf_need(Buf *b, size_t extra) {
    if (b->len + extra <= b->cap) return;
    size_t nc = b->cap ? b->cap * 2 : 8192;
    while (nc < b->len + extra) nc *= 2;
    b->data = (uint8_t *)realloc(b->data, nc);
    if (!b->data) die("oom");
    b->cap = nc;
}
static void buf_bytes(Buf *b, const void *p, size_t n) {
    if (n == 0) return;
    buf_need(b, n);
    memcpy(b->data + b->len, p, n);
    b->len += n;
}
static void buf_str(Buf *b, const char *s) { buf_bytes(b, s, strlen(s)); }
static void buf_ch(Buf *b, char c) { buf_bytes(b, &c, 1); }
static void buf_spaces(Buf *b, int n) { for (int i = 0; i < n; i++) buf_ch(b, ' '); }

static const char *ns_prefix(uint32_t ns) {
    switch (ns) {
        case 1: return "svg ";
        case 2: return "math ";
        case 3: return "xlink ";
        case 4: return "xml ";
        case 5: return "xmlns ";
        default: return "";
    }
}

typedef struct {
    uint8_t *name;
    size_t name_len;
    uint8_t *val;
    size_t val_len;
    uint32_t ns;
} AttrView;

static void decode_utf8_to_utf16(const uint8_t *s, size_t len, uint16_t **out, size_t *out_len) {
    uint16_t *buf = (uint16_t *)malloc((len + 2) * sizeof(uint16_t));
    if (!buf) die("oom");
    size_t n = 0, i = 0;
    while (i < len) {
        uint32_t cp = s[i++];
        if (cp < 0x80) {
        } else if ((cp & 0xE0) == 0xC0 && i < len) {
            cp = ((cp & 0x1F) << 6) | (s[i++] & 0x3F);
        } else if ((cp & 0xF0) == 0xE0 && i + 1 < len) {
            cp = ((cp & 0x0F) << 12) | ((s[i] & 0x3F) << 6) | (s[i+1] & 0x3F);
            i += 2;
        } else if ((cp & 0xF8) == 0xF0 && i + 2 < len) {
            cp = ((cp & 0x07) << 18) | ((s[i] & 0x3F) << 12) | ((s[i+1] & 0x3F) << 6) | (s[i+2] & 0x3F);
            i += 3;
        } else {
            cp = 0xFFFD;
        }
        if (cp <= 0xFFFF) {
            buf[n++] = (uint16_t)cp;
        } else {
            cp -= 0x10000;
            buf[n++] = (uint16_t)(0xD800 + (cp >> 10));
            buf[n++] = (uint16_t)(0xDC00 + (cp & 0x3FF));
        }
    }
    *out = buf;
    *out_len = n;
}

static int attr_cmp(const void *pa, const void *pb) {
    const AttrView *a = (const AttrView *)pa;
    const AttrView *b = (const AttrView *)pb;
    uint16_t *ua, *ub;
    size_t la, lb;
    decode_utf8_to_utf16(a->name, a->name_len, &ua, &la);
    decode_utf8_to_utf16(b->name, b->name_len, &ub, &lb);
    size_t n = la < lb ? la : lb;
    int r = 0;
    for (size_t i = 0; i < n; i++) {
        if (ua[i] != ub[i]) { r = ua[i] < ub[i] ? -1 : 1; break; }
    }
    if (r == 0) r = (la < lb) ? -1 : (la > lb ? 1 : 0);
    free(ua); free(ub);
    return r;
}

static void walk(void *doc, uint32_t id, int depth, Buf *out) {
    if (id == 0) return;
    DomNode *n = ht_dom_node(doc, id);
    if (!n) return;
    uint32_t kind = n->kind_flags & 7;
    uint32_t ns = (n->kind_flags >> 3) & 7;
    const char *pref = "|";
    int pad = depth > 0 ? 2 * depth - 1 : 0;
    int inner = 2 * depth + 1;
    if (kind == 2) { // element
        Pair nm = ht_dom_atom_str(doc, n->local_name);
        buf_str(out, pref); buf_spaces(out, pad);
        buf_ch(out, '<');
        buf_str(out, ns_prefix(ns));
        buf_bytes(out, (const void *)(uintptr_t)nm.a, (size_t)nm.b);
        buf_str(out, ">\n");
        uint32_t ac = n->payload_b & 0xFFFF;
        if (ac > 0) {
            AttrView *av = (AttrView *)calloc(ac, sizeof(AttrView));
            if (!av) die("oom");
            for (uint32_t i = 0; i < ac; i++) {
                Attr *a = ht_dom_attr_at(doc, id, i);
                Pair an = ht_dom_atom_str(doc, a->name_atom);
                const char *ap = ns_prefix(a->ns);
                size_t plag = strlen(ap), nl = (size_t)an.b;
                av[i].name = (uint8_t *)malloc(plag + nl + 1);
                if (!av[i].name) die("oom");
                memcpy(av[i].name, ap, plag);
                memcpy(av[i].name + plag, (const void *)(uintptr_t)an.a, nl);
                av[i].name_len = plag + nl;
                av[i].name[plag + nl] = 0;
                av[i].ns = a->ns;
                av[i].val_len = a->val_len;
                av[i].val = a->val_len ? ht_dom_str_ptr(doc, a->val_off) : NULL;
            }
            qsort(av, ac, sizeof(AttrView), attr_cmp);
            for (uint32_t i = 0; i < ac; i++) {
                buf_str(out, pref); buf_spaces(out, inner);
                buf_bytes(out, av[i].name, av[i].name_len);
                buf_str(out, "=\"");
                if (av[i].val_len) buf_bytes(out, av[i].val, av[i].val_len);
                buf_str(out, "\"\n");
                free(av[i].name);
            }
            free(av);
        }
        if (n->aux != 0) { // template content
            buf_str(out, pref); buf_spaces(out, inner);
            buf_str(out, "content\n");
            DomNode *frag = ht_dom_node(doc, n->aux);
            if (frag) {
                uint32_t c = frag->first_child;
                while (c != 0) {
                    DomNode *cn = ht_dom_node(doc, c);
                    if (!cn) break;
                    walk(doc, c, depth + 2, out);
                    c = cn->next_sib;
                }
            }
        }
    } else if (kind == 3) { // text
        buf_str(out, pref); buf_spaces(out, pad); buf_ch(out, '"');
        if (n->payload_b) buf_bytes(out, ht_dom_str_ptr(doc, n->payload_a), n->payload_b);
        buf_str(out, "\"\n");
    } else if (kind == 4) { // comment
        buf_str(out, pref); buf_spaces(out, pad); buf_str(out, "<!-- ");
        if (n->payload_b) buf_bytes(out, ht_dom_str_ptr(doc, n->payload_a), n->payload_b);
        buf_str(out, " -->\n");
    } else if (kind == 5) { // doctype
        buf_str(out, pref); buf_spaces(out, pad);
        Pair nm = ht_dom_atom_str(doc, n->local_name);
        if (nm.b == 0) {
            buf_str(out, "<!DOCTYPE >\n");
        } else {
            uint32_t *ex = ht_dom_doctype_extra(doc, id);
            uint32_t po = ex ? ex[0] : 0, pl = ex ? ex[1] : 0;
            uint32_t so = ex ? ex[2] : 0, sl = ex ? ex[3] : 0;
            buf_str(out, "<!DOCTYPE ");
            buf_bytes(out, (const void *)(uintptr_t)nm.a, (size_t)nm.b);
            if (pl > 0 || sl > 0) {
                buf_str(out, " \"");
                if (pl > 0) buf_bytes(out, ht_dom_str_ptr(doc, po), pl);
                buf_str(out, "\" \"");
                if (sl > 0) buf_bytes(out, ht_dom_str_ptr(doc, so), sl);
                buf_str(out, "\"");
            }
            buf_str(out, ">\n");
        }
    } else if (kind == 7) { // processing instruction
        buf_str(out, pref); buf_spaces(out, pad); buf_str(out, "<?");
        Pair t = ht_dom_atom_str(doc, n->local_name);
        buf_bytes(out, (const void *)(uintptr_t)t.a, (size_t)t.b);
        buf_ch(out, ' ');
        if (n->payload_b) buf_bytes(out, ht_dom_str_ptr(doc, n->payload_a), n->payload_b);
        buf_str(out, "?>\n");
    }
    if (kind != 1 && kind != 6) {
        uint32_t c = n->first_child;
        // Save next before walking? Child walking doesn't mutate DOM, safe
        while (c != 0) {
            DomNode *cn = ht_dom_node(doc, c);
            if (!cn) break;
            walk(doc, c, depth + 1, out);
            c = cn->next_sib;
        }
    }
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

int main(void) {
    uint8_t *doc_mem = (uint8_t *)calloc(1, 1024);
    uint8_t *parser_mem = (uint8_t *)calloc(1, 2048);
    if (!doc_mem || !parser_mem) die("oom");
    for (;;) {
        uint32_t total_len;
        if (!read_u32(stdin, &total_len)) break;
        if (total_len == 0xFFFFFFFFu) break;
        uint8_t *req = (uint8_t *)malloc(total_len ? total_len : 1);
        if (!req) die("oom");
        if (total_len && fread(req, 1, total_len, stdin) != total_len) die("short read");
        size_t rp = 0;
        #define RD32(v) do { if (rp + 4 > total_len) die("bad req"); (v) = (uint32_t)req[rp] | ((uint32_t)req[rp+1]<<8) | ((uint32_t)req[rp+2]<<16) | ((uint32_t)req[rp+3]<<24); rp += 4; } while (0)
        uint32_t mode, scripting, ctx_ns, ctx_len, input_len;
        RD32(mode); RD32(scripting); RD32(ctx_ns); RD32(ctx_len);
        const uint8_t *ctx_ptr = req + rp; rp += ctx_len;
        RD32(input_len);
        const uint8_t *input_ptr = req + rp; rp += input_len;
        if (rp > total_len) die("req overflow");
        if (ht_dom_init(doc_mem, (uint64_t)(uintptr_t)&c_alloc, (uint64_t)(uintptr_t)&c_free, 0) != 0)
            die("dom_init");
        uint32_t root = 0;
        if (mode == 0) {
            ht_tree_init(parser_mem, doc_mem, scripting);
            root = 0;
        } else {
            uint32_t catom = ht_dom_intern_atom(doc_mem, ctx_ptr, ctx_len);
            uint32_t st = ht_tree_fragment_init(parser_mem, doc_mem, ctx_ns, catom, scripting);
            if (st != 0) die("frag init oom");
            root = ht_tree_root(parser_mem);
        }
        ht_tree_feed(parser_mem, input_ptr, input_len);
        ht_tree_end(parser_mem);
        uint32_t run_st = 0;
        for (int guard = 0; guard < 16; guard++) {
            run_st = ht_tree_run(parser_mem);
            if (run_st != 0) break;
        }
        if (run_st == 2) die("tree oom");
        Buf out = {0};
        buf_str(&out, "#document\n");
        if (mode == 0) {
            DomNode *docn = ht_dom_node(doc_mem, 1);
            if (docn) {
                uint32_t c = docn->first_child;
                while (c != 0) {
                    DomNode *cn = ht_dom_node(doc_mem, c);
                    if (!cn) break;
                    walk(doc_mem, c, 1, &out);
                    c = cn->next_sib;
                }
            }
        } else {
            DomNode *rn = ht_dom_node(doc_mem, root);
            if (rn) {
                uint32_t c = rn->first_child;
                while (c != 0) {
                    DomNode *cn = ht_dom_node(doc_mem, c);
                    if (!cn) break;
                    walk(doc_mem, c, 1, &out);
                    c = cn->next_sib;
                }
            }
        }
        ht_tree_destroy(parser_mem);
        ht_dom_reset(doc_mem);
        free(req);
        write_u32(stdout, (uint32_t)out.len);
        if (out.len) fwrite(out.data, 1, out.len, stdout);
        fflush(stdout);
        free(out.data);
        #undef RD32
    }
    free(doc_mem);
    free(parser_mem);
    return 0;
}

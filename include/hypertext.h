/* ============================================================================
 * hypertext.h — Portable, Zero-Libc, Zero-Global-State C ABI for Hypertext
 * (Standalone WHATWG HTML Living Standard engine)
 *
 * Contract:
 *   - Freestanding x86_64 SysV + AArch64 AAPCS64 relocatable library
 *     (libhypertext.a / libhypertext.so): zero libc calls, zero OS syscalls,
 *     zero internal heap allocations, zero mutable global state.
 *   - Caller owns all document, parser, tokenizer, output and input storage.
 *   - All engine allocations go through the <ht_alloc_fn>/<ht_free_fn> hooks
 *     supplied to ht_dom_init(); hooks may be C malloc/free wrappers.
 *   - DomNode is exactly 32 bytes; Attr is exactly 16 bytes.
 *   - Serializer output length is always the required byte count, even when
 *     the caller-provided buffer is smaller (compare return value with cap).
 * ============================================================================ */

#ifndef HYPERTEXT_H
#define HYPERTEXT_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#if defined(__cplusplus)
#define HT_STATIC_ASSERT(cond, msg) static_assert((cond), msg)
#elif (defined(__STDC_VERSION__) && __STDC_VERSION__ >= 201112L) || defined(__GNUC__) || defined(__clang__)
#define HT_STATIC_ASSERT(cond, msg) _Static_assert((cond), msg)
#else
#define HT_STATIC_ASSERT(cond, msg) typedef char ht_static_assert_##__LINE__[(cond) ? 1 : -1]
#endif

/* ------------------------------------------------------------------------- */
/* Version & limits                                                           */
/* ------------------------------------------------------------------------- */

#define HT_VERSION_MAJOR 1u
#define HT_VERSION_MINOR 0u
#define HT_VERSION_PATCH 0u

#define HT_DOC_SIZE    168u
#define HT_ATTR_SIZE    16u
#define HT_NODE_SIZE    32u
#define HT_TOKEN_SIZE   88u
#define HT_TOK_SIZE    488u
#define HT_PARSER_SIZE 736u

/* Node IDs; 0 is the null node. Document root is always 1 after ht_dom_init(). */
typedef uint32_t ht_node_id;

enum {
    HT_NODE_NULL       = 0u,
    HT_NODE_DOCUMENT   = 1u,
    HT_NODE_ELEMENT    = 2u,
    HT_NODE_TEXT       = 3u,
    HT_NODE_COMMENT    = 4u,
    HT_NODE_DOCTYPE    = 5u,
    HT_NODE_DOCFRAG    = 6u,
    HT_NODE_PI         = 7u
};

/* Namespace IDs stored in DomNode kind_flags bits 3..5 and Attr.ns. */
enum {
    HT_NS_HTML  = 0u,
    HT_NS_SVG   = 1u,
    HT_NS_MATHML = 2u,
    HT_NS_XLINK = 3u,
    HT_NS_XML   = 4u,
    HT_NS_XMLNS = 5u
};

enum {
    HT_QUIRKS_NONE    = 0u,
    HT_QUIRKS_FULL    = 1u,
    HT_QUIRKS_LIMITED = 2u
};

/* Shadow root flags (stored on the shadow root docfrag, payload_a). */
enum {
    HT_SHADOW_MODE_OPEN        = 1u << 0,
    HT_SHADOW_MODE_CLOSED      = 1u << 1,
    HT_SHADOW_DELEGATES_FOCUS  = 1u << 2,
    HT_SHADOW_CLONABLE         = 1u << 3,
    HT_SHADOW_SERIALIZABLE     = 1u << 4,
    HT_SHADOW_SLOT_MANUAL      = 1u << 5,
    HT_SHADOW_DECLARATIVE      = 1u << 6
};

/* Returned in ht_str_view_t.len by ht_dom_get_attr() when attribute is absent. */
#define HT_ATTR_NOT_FOUND 0xFFFFFFFFULL

/* DOM mutation event kinds delivered to ht_mutation_hooks_t.on_mutation. */
enum {
    HT_MUT_INSERT = 1u,
    HT_MUT_REMOVE = 2u,
    HT_MUT_ATTR   = 3u,
    HT_MUT_TEXT   = 4u
};

/* Tokenizer token kinds. */
enum {
    HT_TOK_EOF                   = 0u,
    HT_TOK_START_TAG             = 1u,
    HT_TOK_END_TAG               = 2u,
    HT_TOK_COMMENT               = 3u,
    HT_TOK_DOCTYPE               = 4u,
    HT_TOK_CHARACTER             = 5u,
    HT_TOK_PROCESSING_INSTRUCTION = 6u
};

enum {
    HT_TOK_STATUS_NEED_MORE = 0u,
    HT_TOK_STATUS_TOKEN     = 1u,
    HT_TOK_STATUS_OOM       = 2u
};

/* Tokenizer states (WHATWG §13.2.5). */
enum {
    HT_TS_DATA = 0u, HT_TS_RCDATA = 1u, HT_TS_RAWTEXT = 2u, HT_TS_SCRIPT_DATA = 3u,
    HT_TS_PLAINTEXT = 4u, HT_TS_TAG_OPEN = 5u, HT_TS_END_TAG_OPEN = 6u,
    HT_TS_TAG_NAME = 7u, HT_TS_RCDATA_LT = 8u, HT_TS_RCDATA_END_OPEN = 9u,
    HT_TS_RCDATA_END_NAME = 10u, HT_TS_RAWTEXT_LT = 11u, HT_TS_RAWTEXT_END_OPEN = 12u,
    HT_TS_RAWTEXT_END_NAME = 13u, HT_TS_SCRIPT_LT = 14u, HT_TS_SCRIPT_END_OPEN = 15u,
    HT_TS_SCRIPT_END_NAME = 16u, HT_TS_SCRIPT_ESCAPE_START = 17u,
    HT_TS_SCRIPT_ESCAPE_START_DASH = 18u, HT_TS_SCRIPT_ESCAPED = 19u,
    HT_TS_SCRIPT_ESCAPED_DASH = 20u, HT_TS_SCRIPT_ESCAPED_DASH_DASH = 21u,
    HT_TS_SCRIPT_ESCAPED_LT = 22u, HT_TS_SCRIPT_ESCAPED_END_OPEN = 23u,
    HT_TS_SCRIPT_ESCAPED_END_NAME = 24u, HT_TS_SCRIPT_DOUBLE_ESC_START = 25u,
    HT_TS_SCRIPT_DOUBLE_ESC = 26u, HT_TS_SCRIPT_DOUBLE_ESC_DASH = 27u,
    HT_TS_SCRIPT_DOUBLE_ESC_DASH_DASH = 28u, HT_TS_SCRIPT_DOUBLE_ESC_LT = 29u,
    HT_TS_SCRIPT_DOUBLE_ESC_END = 30u, HT_TS_BEFORE_ATTR_NAME = 31u,
    HT_TS_ATTR_NAME = 32u, HT_TS_AFTER_ATTR_NAME = 33u, HT_TS_BEFORE_ATTR_VALUE = 34u,
    HT_TS_ATTR_VALUE_DQ = 35u, HT_TS_ATTR_VALUE_SQ = 36u, HT_TS_ATTR_VALUE_UQ = 37u,
    HT_TS_AFTER_ATTR_VALUE_Q = 38u, HT_TS_SELF_CLOSING = 39u, HT_TS_BOGUS_COMMENT = 41u,
    HT_TS_MARKUP_DECL_OPEN = 42u, HT_TS_COMMENT_START = 43u, HT_TS_COMMENT_START_DASH = 44u,
    HT_TS_COMMENT = 45u, HT_TS_COMMENT_LT = 46u, HT_TS_COMMENT_LT_BANG = 47u,
    HT_TS_COMMENT_LT_BANG_DASH = 48u, HT_TS_COMMENT_LT_BANG_DASH_DASH = 49u,
    HT_TS_COMMENT_END_DASH = 50u, HT_TS_COMMENT_END = 51u, HT_TS_COMMENT_END_BANG = 52u,
    HT_TS_DOCTYPE = 53u, HT_TS_BEFORE_DOCTYPE_NAME = 54u, HT_TS_DOCTYPE_NAME = 55u,
    HT_TS_AFTER_DOCTYPE_NAME = 56u, HT_TS_AFTER_DOCTYPE_PUBLIC_KW = 57u,
    HT_TS_BEFORE_DOCTYPE_PUBLIC_ID = 58u, HT_TS_DOCTYPE_PUBLIC_ID_DQ = 59u,
    HT_TS_DOCTYPE_PUBLIC_ID_SQ = 60u, HT_TS_AFTER_DOCTYPE_PUBLIC_ID = 61u,
    HT_TS_BETWEEN_DOCTYPE_IDS = 62u, HT_TS_AFTER_DOCTYPE_SYSTEM_KW = 63u,
    HT_TS_BEFORE_DOCTYPE_SYSTEM_ID = 64u, HT_TS_DOCTYPE_SYSTEM_ID_DQ = 65u,
    HT_TS_DOCTYPE_SYSTEM_ID_SQ = 66u, HT_TS_AFTER_DOCTYPE_SYSTEM_ID = 67u,
    HT_TS_BOGUS_DOCTYPE = 68u, HT_TS_CDATA = 69u, HT_TS_CDATA_BRACKET = 70u,
    HT_TS_CDATA_END = 71u, HT_TS_PI_OPEN = 72u, HT_TS_PI_TARGET = 73u,
    HT_TS_AFTER_PI_TARGET = 74u, HT_TS_PI_DATA = 75u, HT_TS_PI_QUESTIONABLE = 76u
};

/* Tree-builder status codes. */
enum {
    HT_PARSE_STATUS_NEED_MORE       = 0u,
    HT_PARSE_STATUS_DONE            = 1u,
    HT_PARSE_STATUS_OOM             = 2u,
    HT_PARSE_STATUS_SCRIPT          = 3u,
    HT_PARSE_STATUS_ENCODING_SWITCH = 4u
};

/* WHATWG §13.2.2 / §13.2.6 parse error codes. */
enum {
    HT_ERR_DUPLICATE_ATTRIBUTE = 1u,
    HT_ERR_UNEXPECTED_NULL_CHARACTER = 2u,
    HT_ERR_EOF_IN_TAG = 3u,
    HT_ERR_EOF_IN_COMMENT = 4u,
    HT_ERR_EOF_IN_DOCTYPE = 5u,
    HT_ERR_ABRUPT_CLOSING_OF_EMPTY_COMMENT = 6u,
    HT_ERR_MISSING_WHITESPACE_BETWEEN_ATTRIBUTES = 7u,
    HT_ERR_UNEXPECTED_SOLIDUS_IN_TAG = 8u,
    HT_ERR_INVALID_FIRST_CHARACTER_OF_TAG_NAME = 9u,
    HT_ERR_END_TAG_WITH_ATTRIBUTES = 10u,
    HT_ERR_END_TAG_WITH_TRAILING_SOLIDUS = 11u,
    HT_ERR_MISSING_SEMICOLON_AFTER_CHARACTER_REFERENCE = 12u,
    HT_ERR_UNKNOWN_NAMED_CHARACTER_REFERENCE = 13u,
    HT_ERR_NULL_CHARACTER_REFERENCE = 14u,
    HT_ERR_SURROGATE_CHARACTER_REFERENCE = 15u,
    HT_ERR_CHARACTER_REFERENCE_OUTSIDE_UNICODE_RANGE = 16u,
    HT_ERR_UNEXPECTED_CHARACTER_IN_UNQUOTED_ATTRIBUTE_VALUE = 17u,
    HT_ERR_UNEXPECTED_CHARACTER_IN_ATTRIBUTE_NAME = 18u,
    HT_ERR_EXPECTED_DOCTYPE_BUT_GOT_OTHER = 19u,
    HT_ERR_UNEXPECTED_END_TAG = 20u,
    HT_ERR_UNEXPECTED_START_TAG = 21u,
    HT_ERR_UNEXPECTED_DOCTYPE = 22u,
    HT_ERR_NON_VOID_HTML_ELEMENT_START_TAG_WITH_TRAILING_SOLIDUS = 23u,
    HT_ERR_MISNESTED_FORMATTING_ELEMENTS = 24u,
    HT_ERR_FOSTER_PARENTING = 25u,
    HT_ERR_ABSENCE_OF_DIGITS_IN_NUMERIC_CHARACTER_REFERENCE = 26u
};

/* WHATWG encoding canonical IDs (same numeric IDs as src/encoding_defs.hydro). */
enum {
    HT_ENC_NONE = 0u, HT_ENC_UTF8 = 1u, HT_ENC_UTF16LE = 2u, HT_ENC_UTF16BE = 3u,
    HT_ENC_REPLACEMENT = 4u, HT_ENC_X_USER_DEFINED = 5u, HT_ENC_IBM866 = 6u,
    HT_ENC_ISO_8859_2 = 7u, HT_ENC_ISO_8859_3 = 8u, HT_ENC_ISO_8859_4 = 9u,
    HT_ENC_ISO_8859_5 = 10u, HT_ENC_ISO_8859_6 = 11u, HT_ENC_ISO_8859_7 = 12u,
    HT_ENC_ISO_8859_8 = 13u, HT_ENC_ISO_8859_8_I = 14u, HT_ENC_ISO_8859_10 = 15u,
    HT_ENC_ISO_8859_13 = 16u, HT_ENC_ISO_8859_14 = 17u, HT_ENC_ISO_8859_15 = 18u,
    HT_ENC_ISO_8859_16 = 19u, HT_ENC_KOI8_R = 20u, HT_ENC_KOI8_U = 21u,
    HT_ENC_MACINTOSH = 22u, HT_ENC_WINDOWS_874 = 23u, HT_ENC_WINDOWS_1250 = 24u,
    HT_ENC_WINDOWS_1251 = 25u, HT_ENC_WINDOWS_1252 = 26u, HT_ENC_WINDOWS_1253 = 27u,
    HT_ENC_WINDOWS_1254 = 28u, HT_ENC_WINDOWS_1255 = 29u, HT_ENC_WINDOWS_1256 = 30u,
    HT_ENC_WINDOWS_1257 = 31u, HT_ENC_WINDOWS_1258 = 32u,
    HT_ENC_X_MAC_CYRILLIC = 33u, HT_ENC_GBK = 34u, HT_ENC_GB18030 = 35u,
    HT_ENC_BIG5 = 36u, HT_ENC_EUC_JP = 37u, HT_ENC_ISO_2022_JP = 38u,
    HT_ENC_SHIFT_JIS = 39u, HT_ENC_EUC_KR = 40u
};

/* ------------------------------------------------------------------------- */
/* Compact DOM structures                                                     */
/* ------------------------------------------------------------------------- */

typedef struct ht_node {
    uint16_t kind_flags; /* low 3 bits kind, bits 3..5 namespace, upper flags */
    uint16_t local_name; /* atom id */
    uint32_t parent;
    uint32_t first_child;
    uint32_t prev_sib;   /* circular: first_child.prev_sib == last_child */
    uint32_t next_sib;   /* linear: 0 at end of sibling list */
    uint32_t payload_a;
    uint32_t payload_b;
    uint32_t aux;        /* template contents docfrag for <template> elements */
} ht_node_t;

typedef struct ht_attr {
    uint16_t name_atom;
    uint16_t ns;
    uint32_t val_off;
    uint32_t val_len;
    uint32_t extra;
} ht_attr_t;

typedef struct ht_atom_view {
    const uint8_t *ptr;
    uint64_t len;
} ht_atom_view_t;

typedef ht_atom_view_t ht_str_view_t;

/* Returned by ht_enc_sniff(); 16 bytes so ret0/ret1 carry encoding/bom_len on SysV x64 & AAPCS64. */
typedef struct ht_sniff_result {
    uint64_t encoding;
    uint64_t bom_len;
} ht_sniff_result_t;

typedef struct ht_mutation_hooks {
    void (*on_mutation)(void *ctx, uint32_t event_kind, uint32_t node_id);
    void *ctx;
} ht_mutation_hooks_t;

typedef struct ht_decoded_input {
    uint8_t *ptr;
    uint64_t len;
    uint32_t encoding;
    uint32_t bom_len;
    uint64_t alloc_bytes;
} ht_decoded_input_t;

/* Caller-owned opaque storage (alignment 8; exact sizes proven by the engine). */
typedef struct ht_doc {
    uint64_t _opaque[HT_DOC_SIZE / 8];
} ht_doc_t;

typedef struct ht_tok {
    uint64_t _opaque[HT_TOK_SIZE / 8];
} ht_tok_t;

typedef struct ht_parser {
    uint64_t _opaque[HT_PARSER_SIZE / 8];
} ht_parser_t;

/* Exact token layout (accessible between ht_tok_next calls). */
typedef struct ht_token {
    uint32_t kind;
    uint32_t self_closing;
    uint32_t name_atom;
    ht_attr_t *attrs;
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
} ht_token_t;

HT_STATIC_ASSERT(sizeof(ht_node_t) == HT_NODE_SIZE, "ht_node_t must be 32 bytes");
HT_STATIC_ASSERT(sizeof(ht_attr_t) == HT_ATTR_SIZE, "ht_attr_t must be 16 bytes");
HT_STATIC_ASSERT(sizeof(ht_token_t) == HT_TOKEN_SIZE, "ht_token_t must be 88 bytes");
HT_STATIC_ASSERT(sizeof(ht_doc_t) == HT_DOC_SIZE, "ht_doc_t must be 168 bytes");
HT_STATIC_ASSERT(sizeof(ht_tok_t) == HT_TOK_SIZE, "ht_tok_t must be 488 bytes");
HT_STATIC_ASSERT(sizeof(ht_parser_t) == HT_PARSER_SIZE, "ht_parser_t must be 736 bytes");
HT_STATIC_ASSERT(sizeof(ht_decoded_input_t) == 32, "ht_decoded_input_t must be 32 bytes");
HT_STATIC_ASSERT(sizeof(ht_mutation_hooks_t) == 16, "ht_mutation_hooks_t must be 16 bytes");
HT_STATIC_ASSERT(sizeof(ht_sniff_result_t) == 16, "ht_sniff_result_t must be 16 bytes");

/* ------------------------------------------------------------------------- */
/* Caller allocation & serializer sink hooks                                  */
/* ------------------------------------------------------------------------- */

typedef void *(*ht_alloc_fn)(void *ctx, uint64_t bytes);
typedef void  (*ht_free_fn)(void *ctx, void *ptr, uint64_t bytes);

/* Streaming serializer write callback. Return 0 to continue, non-zero to stop. */
typedef uint64_t (*ht_write_fn)(void *ctx, const uint8_t *ptr, uint64_t len);

/* Parse error callback (tokenizer and tree builder). */
typedef void (*ht_error_fn)(void *ctx, uint32_t err_code, uint64_t byte_offset);

/* ------------------------------------------------------------------------- */
/* High-level parse / serialize / dump                                        */
/* ------------------------------------------------------------------------- */

/* Initialize a caller-owned Doc. Document root node id is 1.
 * Returns 0 (DOM_OK) on success, 1 on out-of-memory. */
uint32_t ht_dom_init(ht_doc_t *doc, ht_alloc_fn alloc_fn, ht_free_fn free_fn, void *ctx);

/* Free all arenas owned by Doc. Does not free the Doc storage itself.
 * After reset, the Doc may be reused directly or re-initialized via ht_dom_init(). */
void ht_dom_reset(ht_doc_t *doc);

/* Alias of ht_dom_reset(): release all arenas owned by Doc. */
void ht_dom_destroy(ht_doc_t *doc);

/* Parse UTF-8 HTML (no encoding sniff/transcode). Creates a temporary parser,
 * parses the complete input, and returns the document root element id
 * (returns 0 on OOM). Scripting is 0 or 1. */
uint32_t ht_parse_utf8(ht_doc_t *doc, const uint8_t *src, uint64_t len, uint32_t scripting);

/* Parse bytes with full WHATWG encoding sniffing (BOM, <meta charset> prescan,
 * single-byte/UTF-16 transcoding). transport_enc == 0 means auto-detect. */
uint32_t ht_parse_html(ht_doc_t *doc, const uint8_t *src, uint64_t len,
                       uint32_t transport_enc, uint32_t scripting);

/* Parse a UTF-8 HTML fragment. Returns the detached fragment root element id
 * whose children are the parsed fragment (0 on OOM). */
uint32_t ht_parse_fragment_utf8(ht_doc_t *doc, uint32_t context_ns, uint32_t context_atom,
                                const uint8_t *src, uint64_t len, uint32_t scripting);

/* Serialize a node including itself (Document/DocumentFragment serialize their
 * children). root == 0 serializes the Document root. Returns the required byte
 * count; if result > cap the output was truncated (buf must hold cap bytes). */
uint64_t ht_serialize_html(ht_doc_t *doc, uint32_t root, uint8_t *buf, uint64_t cap,
                           uint32_t scripting);

/* WHATWG HTML fragment serialization: serialize children of target
 * (a <template> element serializes its template contents). */
uint64_t ht_serialize_fragment(ht_doc_t *doc, uint32_t target, uint8_t *buf, uint64_t cap,
                               uint32_t scripting);

/* Like ht_serialize_html / ht_serialize_fragment but with declarative shadow
 * root serialization control. include_shadow != 0 emits serializable shadow
 * roots as <template shadowrootmode="..."> wrappers before light-DOM children;
 * include_shadow == 0 omits all shadow roots. */
uint64_t ht_serialize_html_shadow(ht_doc_t *doc, uint32_t root, uint8_t *buf, uint64_t cap,
                                  uint32_t scripting, uint32_t include_shadow);
uint64_t ht_serialize_fragment_shadow(ht_doc_t *doc, uint32_t target, uint8_t *buf, uint64_t cap,
                                      uint32_t scripting, uint32_t include_shadow);

/* Serialize the WPT / html5lib #document tree dump of root's children
 * (root == 0 uses the Document root). Returns the required byte count. */
uint64_t ht_dump_tree(ht_doc_t *doc, uint32_t root, uint8_t *buf, uint64_t cap);

/* Streaming HTML serialization to a caller write callback (root == 0 uses Document root).
 * Returns total bytes emitted. */
uint64_t ht_serialize_html_cb(ht_doc_t *doc, uint32_t root, ht_write_fn write_fn,
                              void *ctx, uint32_t scripting);

/* Streaming WHATWG HTML fragment serialization of target's children to write_fn.
 * Returns total bytes emitted. */
uint64_t ht_serialize_fragment_cb(ht_doc_t *doc, uint32_t target, ht_write_fn write_fn,
                                  void *ctx, uint32_t scripting);

/* Streaming WPT / html5lib #document tree dump to write_fn (root == 0 uses Document root).
 * Returns total bytes emitted. */
uint64_t ht_dump_tree_cb(ht_doc_t *doc, uint32_t root, ht_write_fn write_fn, void *ctx);

/* ------------------------------------------------------------------------- */
/* DOM core                                                                   */
/* ------------------------------------------------------------------------- */

/* Return the Document root node id (0 if none allocated yet). */
uint32_t ht_dom_root(const ht_doc_t *doc);

/* Return the Document's DOCTYPE node id (0 if none). */
uint32_t ht_dom_doctype(const ht_doc_t *doc);

/* Return the Document's quirks mode (HT_QUIRKS_NONE / FULL / LIMITED). */
uint32_t ht_dom_quirks_mode(const ht_doc_t *doc);

/* Return the number of allocated nodes in the Document. */
uint32_t ht_dom_node_count(const ht_doc_t *doc);

ht_node_t *ht_dom_node(const ht_doc_t *doc, uint32_t id);
ht_attr_t *ht_dom_attr_at(const ht_doc_t *doc, uint32_t el_id, uint32_t i);
ht_atom_view_t ht_dom_atom_str(const ht_doc_t *doc, uint32_t atom);
uint32_t ht_dom_intern_atom(ht_doc_t *doc, const uint8_t *ptr, uint64_t len);
uint8_t *ht_dom_str_ptr(const ht_doc_t *doc, uint32_t off);

uint32_t ht_dom_create_element(ht_doc_t *doc, uint32_t ns, uint32_t name_atom);
uint32_t ht_dom_create_text(ht_doc_t *doc, const uint8_t *ptr, uint32_t len);
uint32_t ht_dom_create_comment(ht_doc_t *doc, const uint8_t *ptr, uint32_t len);
uint32_t ht_dom_create_docfrag(ht_doc_t *doc);
uint32_t ht_dom_create_pi(ht_doc_t *doc, const uint8_t *target_ptr, uint64_t target_len,
                          const uint8_t *data_ptr, uint32_t data_len);
uint32_t ht_dom_create_doctype(ht_doc_t *doc, uint32_t name_atom,
                               const uint8_t *pub_ptr, uint32_t pub_len,
                               const uint8_t *sys_ptr, uint32_t sys_len);

uint32_t ht_dom_template_content(const ht_doc_t *doc, uint32_t el_id);

/* Shadow DOM. ht_dom_attach_shadow() attaches a shadow root docfrag to a valid
 * HTML shadow host and returns its id (0 on invalid host/flags or duplicate).
 * HT_SHADOW_DECLARATIVE marks a declarative shadow root. */
uint32_t ht_dom_attach_shadow(ht_doc_t *doc, uint32_t host_id, uint32_t flags);
uint32_t ht_dom_shadow_root(const ht_doc_t *doc, uint32_t host_id);
uint32_t ht_dom_shadow_flags(const ht_doc_t *doc, uint32_t shadow_id);
uint32_t ht_dom_shadow_host(const ht_doc_t *doc, uint32_t shadow_id);
uint32_t *ht_dom_doctype_extra(const ht_doc_t *doc, uint32_t id);
uint32_t ht_dom_append_child(ht_doc_t *doc, uint32_t parent, uint32_t child);
uint32_t ht_dom_insert_before(ht_doc_t *doc, uint32_t parent, uint32_t child, uint32_t ref);
uint32_t ht_dom_remove_child(ht_doc_t *doc, uint32_t parent, uint32_t child);
uint32_t ht_dom_parent_of(const ht_doc_t *doc, uint32_t id);
uint32_t ht_dom_first_child_of(const ht_doc_t *doc, uint32_t id);
uint32_t ht_dom_next_sibling_of(const ht_doc_t *doc, uint32_t id);
uint32_t ht_dom_prev_sibling_of(const ht_doc_t *doc, uint32_t id);
uint32_t ht_dom_last_child_of(const ht_doc_t *doc, uint32_t id);
uint32_t ht_dom_find_element(const ht_doc_t *doc, uint32_t root_id,
                             uint32_t ns, uint32_t name_atom);
/* Look up an attribute value by (name_atom, ns). Returns len == HT_ATTR_NOT_FOUND
 * when the attribute is absent, or (ptr, len) when present. */
ht_str_view_t ht_dom_get_attr(const ht_doc_t *doc, uint32_t el_id,
                              uint32_t name_atom, uint32_t ns);

uint32_t ht_dom_set_attr(ht_doc_t *doc, uint32_t el_id, uint32_t name_atom, uint32_t ns,
                         const uint8_t *val_ptr, uint32_t val_len);
uint32_t ht_dom_set_attr_raw(ht_doc_t *doc, uint32_t el_id, uint32_t name_atom, uint32_t ns,
                             const uint8_t *val_ptr, uint32_t val_len);
uint32_t ht_dom_remove_attr(ht_doc_t *doc, uint32_t el_id, uint32_t name_atom, uint32_t ns);

/* Return UTF-8 text payload of a Text, Comment, or ProcessingInstruction node
 * (returns { NULL, 0 } for other node kinds or empty payloads). */
ht_str_view_t ht_dom_node_text(const ht_doc_t *doc, uint32_t id);

/* Replace UTF-8 payload of a Text, Comment, or ProcessingInstruction node
 * (fires HT_MUT_TEXT). Returns 1 on success, 0 on invalid node kind or OOM. */
uint32_t ht_dom_set_text(ht_doc_t *doc, uint32_t id, const uint8_t *ptr, uint32_t len);

/* Find the first element under root_id (0 = Document root) whose HTML id
 * attribute matches (id_ptr, id_len). Returns 0 if not found. */
uint32_t ht_dom_get_element_by_id(const ht_doc_t *doc, uint32_t root_id,
                                  const uint8_t *id_ptr, uint32_t id_len);

/* Return 1 if el_id has an HTML class attribute containing the exact ASCII
 * whitespace-delimited token (cls_ptr, cls_len), else 0. */
uint32_t ht_dom_has_class(const ht_doc_t *doc, uint32_t el_id,
                          const uint8_t *cls_ptr, uint32_t cls_len);

/* Clone src_id (shallow if deep == 0, deep including <template> contents if
 * deep != 0). Returns the detached clone node id, or 0 on error/OOM. */
uint32_t ht_dom_clone_node(ht_doc_t *doc, uint32_t src_id, uint32_t deep);

/* Concatenate UTF-8 text content of root_id into dst[0..cap) (per WHATWG DOM:
 * Text/Comment/PI copy their own payload; Element/DocFrag concatenate
 * descendant Text nodes; Document and DocumentType return 0). Returns the
 * required byte count. */
uint64_t ht_dom_text_content(const ht_doc_t *doc, uint32_t root_id,
                             uint8_t *dst, uint64_t cap);

/* Parse UTF-8 HTML fragment in el_id's context and replace el_id's children
 * (or template contents for <template>; fires HT_MUT_INSERT).
 * Returns 1 on success, 0 on invalid element or OOM. */
uint32_t ht_dom_set_inner_html(ht_doc_t *doc, uint32_t el_id,
                               const uint8_t *src, uint64_t len, uint32_t scripting);

/* Install (or clear with NULL) mutation notification hooks on Doc. */
void ht_dom_set_mutation_hooks(ht_doc_t *doc, ht_mutation_hooks_t *hooks);

uint32_t ht_dom_node_kind(const ht_node_t *node);
uint32_t ht_dom_node_ns(const ht_node_t *node);
uint32_t ht_dom_node_name_atom(const ht_node_t *node);
uint32_t ht_dom_node_attr_count(const ht_node_t *node);

/* ------------------------------------------------------------------------- */
/* Streaming encoding decode                                                  */
/* ------------------------------------------------------------------------- */

/* Sniff/transcode src into UTF-8 allocated from doc. Caller frees with
 * ht_free_decoded(). Returns 0 on success, 1 on OOM. */
uint32_t ht_decode_to_doc(ht_doc_t *doc, const uint8_t *src, uint64_t len,
                          uint32_t transport_enc, ht_decoded_input_t *out);
void ht_free_decoded(ht_doc_t *doc, ht_decoded_input_t *di);

/* Look up a WHATWG encoding label (case-insensitive, trims ASCII whitespace).
 * Returns canonical HT_ENC_* id, or HT_ENC_NONE (0) if unknown. */
uint32_t ht_enc_lookup(const uint8_t *ptr, uint64_t len);

/* Return the canonical WHATWG name for enc_id (empty view if unknown). */
ht_str_view_t ht_enc_name(uint32_t enc_id);

/* Sniff encoding (BOM > transport_enc > <meta charset> prescan > windows-1252).
 * Returns { encoding, bom_len }. */
ht_sniff_result_t ht_enc_sniff(ht_doc_t *doc, const uint8_t *src, uint64_t len,
                               uint32_t transport_enc);

/* ------------------------------------------------------------------------- */
/* Streaming tokenizer                                                        */
/* ------------------------------------------------------------------------- */

uint32_t ht_tok_init(ht_tok_t *tok, ht_doc_t *doc);
void ht_tok_destroy(ht_tok_t *tok);
uint32_t ht_tok_feed(ht_tok_t *tok, const uint8_t *src, uint64_t len);
uint32_t ht_tok_insert_input(ht_tok_t *tok, const uint8_t *src, uint64_t len);
void ht_tok_end(ht_tok_t *tok);
void ht_tok_set_state(ht_tok_t *tok, uint32_t state);
void ht_tok_set_cdata_allowed(ht_tok_t *tok, uint32_t allowed);
void ht_tok_set_last_start(ht_tok_t *tok, uint32_t atom);
void ht_tok_set_scripting(ht_tok_t *tok, uint32_t on);
void ht_tok_set_error_cb(ht_tok_t *tok, ht_error_fn fn, void *ctx);
uint32_t ht_tok_next(ht_tok_t *tok, ht_token_t *out);

/* ------------------------------------------------------------------------- */
/* Streaming tree builder                                                     */
/* ------------------------------------------------------------------------- */

uint32_t ht_tree_init(ht_parser_t *parser, ht_doc_t *doc, uint32_t scripting);
void ht_tree_destroy(ht_parser_t *parser);
uint32_t ht_tree_feed(ht_parser_t *parser, const uint8_t *src, uint64_t len);
void ht_tree_end(ht_parser_t *parser);
uint32_t ht_tree_run(ht_parser_t *parser);
uint32_t ht_tree_fragment_init(ht_parser_t *parser, ht_doc_t *doc,
                               uint32_t context_ns, uint32_t context_atom,
                               uint32_t scripting);
uint32_t ht_tree_root(const ht_parser_t *parser);
void ht_tree_set_pause_on_script(ht_parser_t *parser, uint32_t on);
uint32_t ht_tree_script_node(const ht_parser_t *parser);
uint32_t ht_tree_insert_input(ht_parser_t *parser, const uint8_t *src, uint64_t len);

/* Optional open-element stack nesting depth cap (0 = uncapped, default). */
void ht_tree_set_max_depth(ht_parser_t *parser, uint32_t max_depth);

/* Enable/disable declarative shadow root parsing (enabled for document
 * parses, disabled by default for fragment parses). */
void ht_tree_set_allow_declarative_shadow_roots(ht_parser_t *parser, uint32_t on);

/* Parse error callback for tokenizer and tree-builder errors. */
void ht_tree_set_error_cb(ht_parser_t *parser, ht_error_fn fn, void *ctx);

/* Set the parser's current encoding (tentative != 0 enables live <meta charset>
 * late-switch detection; ht_tree_run returns HT_PARSE_STATUS_ENCODING_SWITCH when
 * a different encoding is detected). */
void ht_tree_set_encoding(ht_parser_t *parser, uint32_t enc_id, uint32_t tentative);
uint32_t ht_tree_detected_encoding(const ht_parser_t *parser);

#ifdef __cplusplus
}
#endif

#endif /* HYPERTEXT_H */

# Hypertext — Agent & Developer Guide

Freestanding, zero-libc, zero-global-state, dual-arch (`x86_64` + `aarch64`, 6-ABI portable) **WHATWG HTML Living Standard** engine written in **Hydro** (`src/*.hydro`) and contract-proven **Sapphire** assembly (`hypertext/*.asm`, `cli/hypertext.asm`).

## Layout & Source of Truth
- **`tools/gen_tables.py`**: Deterministic generator for `src/atoms_defs.hydro`, `src/encoding_defs.hydro`, and `hypertext/tables.asm` (2,231 WHATWG named character references DAWG, Windows-1252 C1 table, static tag/attr atoms, SVG/MathML case-adjustment tables, foreign attr namespaces, quirks DOCTYPE table). `src/encoding_defs.hydro` carries the 40 WHATWG encodings / 228 labels.
- **`tools/gen_cjk_tables.py`**: Deterministic generator for `hypertext/cjk_tables.asm` (JIS X 0208/0212, EUC-KR, GB18030, Big5, GB18030 range lookup tables from the WHATWG Encoding Standard index files; do not hand-edit).
- **Hand-written Sapphire (`hypertext/*.asm`, `cli/hypertext.asm`)**:
  - `hypertext/rt.asm`: Portable 6-ABI indirect callback trampolines (page alloc/free hooks, mutation hooks, serializer sink, parse error callbacks).
  - `hypertext/scan.asm`: Guard-page-safe SIMD (`requires=sse2` + `requires=asimd`) + scalar HTML fast scanners (`scan_data`, `scan_attr_dq`, `scan_attr_sq`, `scan_rawtext`, `scan_tag_name`, `ascii_no_cr`).
  - `hypertext/tables.asm`: Generated `.rodata` + lookup helpers (do not hand-edit; regenerate with `make tables`).
  - `hypertext/cjk_tables.asm`: Generated CJK index lookup helpers (`jis0208_cp`, `jis0212_cp`, `euckr_cp`, `gb18030_cp`, `big5_cp`, `gb18030_range_cp`; regenerate with `tools/gen_cjk_tables.py`).
  - `hypertext/lib.asm`: Zero-byte-on-import public Sapphire/Hydro API (`region rodata` + `region text`, `alias` exports, `// hydro:` FFI headers).
  - `hypertext/c_abi.asm`: Freestanding zero-libc C ABI object driver exporting **91 `ht_*` symbols**, **0 undefined symbols** (`include/hypertext.h`, `build/libhypertext.a`, `build/libhypertext.so`).
  - `cli/hypertext.asm`: Cross-OS standalone CLI (`parse`, `tree`, `tokenize`, `fragment <ctx>`, `bench`).
- **Hydro sources (`src/*.hydro` -> `hypertext/*.asm`)**:
  - `src/atoms_defs.hydro`, `src/encoding_defs.hydro`: Generated constants (do not hand-edit).
  - `src/dom.hydro`: 32-byte `DomNode` (incl. `NODE_PROCESSING_INSTRUCTION=7`, `<template>` content docfrag), 16-byte `Attr`, 8-byte `AtomEntry`, shadow-root docfrags & flags (DSD: `HT_SHADOW_*`, `attach_shadow`, `shadow_root`/`flags`/`host`, `HT_SHADOW_CLONABLE` deep-cloning), growable page-0 arenas (4 KiB -> 128 KiB nodes, 2 KiB -> 64 KiB attrs, progressive 4..64 KiB strings), dynamic `AtomTable` (`intern_atom` + `intern_atom_lower`), full DOM Core mutation/query API, JS/CSS side-table hooks.
  - `src/encoding.hydro`: BOM sniffing (UTF-8, UTF-16LE/BE), WHATWG `<meta charset>` prescan, 8-byte SWAR zero-copy UTF-8/ASCII fast path (`scan.ascii_no_cr`), UTF-16 / Windows-1252 / `replacement` / 27 single-byte tables + all 7 CJK multibyte decoders (GBK, GB18030, Big5, EUC-JP, Shift_JIS, ISO-2022-JP, EUC-KR via `hypertext/cjk_tables.asm`) -> UTF-8 transcoding.
  - `src/tokenizer.hydro`: Complete 84-state WHATWG §13.2.5 streaming tokenizer wired to SSE2/NEON `hypertext/scan.asm`, borrowed zero-copy `tok_feed_borrowed` & borrowed character spans, hot-state ordering, PI states, charref DAWG rollback, numeric entities, U+0000 rules, chunk-safe CRLF, 64-bit attribute dedup Bloom filter, `tok_insert_input` re-entrant cursor, opt-in §13.2.2 parse error callbacks (`tok_report_error`, 26 `HT_ERR_*` codes with stream byte offsets).
  - `src/tree.hydro`: Complete 21-insertion-mode WHATWG §13.2.6 tree builder with batched `MODE_TEXT`/`MODE_IN_BODY` character insertion, Adoption Agency Algorithm + Noah's Ark, foster parenting, SVG/MathML foreign content, `<template>`, quirks mode, `selectedcontent` cloning (guarded by `has_selectedcontent`), declarative shadow roots (`<template shadowrootmode=open|closed ...>`, enabled for document parses, disabled by default for fragments), `<script>` pause + re-entrant `document.write()` (`HT_PARSE_STATUS_SCRIPT`, `parser_insert_input`), optional Blink-style `max_depth` cap (0 = uncapped), live `<meta charset>` late-switch (`HT_PARSE_STATUS_ENCODING_SWITCH`), parse error callbacks, §13.4 fragment parsing, PI nodes.
  - `src/serialize.hydro`: Zero-recursion iterative WHATWG §13.3 HTML serializer (`Out` callback or fixed-buffer sink, template contents, void elements, raw-text parents, escaping, namespaced attrs, PI/doctype, `serializableShadowRoots` `<template shadowrootmode>` wrappers) + WPT/`html5lib-tests` `#document` tree formatter (UTF-16 code-unit attribute sort).
  - `src/api.hydro`: Thin high-level zero-state wrappers (`parse_utf8`, `parse_html`, `parse_fragment_utf8`, `serialize_html`, `serialize_fragment`, `serialize_html_shadow`, `serialize_fragment_shadow`, `dump_tree`, callback serializers `*_cb`, and safe DOM getters).
  - **Never hand-edit generated `hypertext/*.asm` compiled from `src/*.hydro`** — edit `src/*.hydro`, run `make hydro`, and commit both.

## Core Invariants
1. **Zero globals, zero libc, zero OS syscalls in `hypertext/`**: All mutable state lives in caller-owned `Doc` and `Parser` structs; all allocations go through caller hooks.
2. **Exact compact layouts**: `sizeof(DomNode) == 32` (circular `prev_sib`, linear `next_sib`), `sizeof(Attr) == 16`, `sizeof(AtomEntry) == 8`, `sizeof(Token) == 88`, `sizeof(Tok) == 488`, `sizeof(Doc) == 168`, `sizeof(Parser) == 736`, verified by `const assert` / `HT_STATIC_ASSERT`.
3. **Zero recursion**: All DOM walks, cloning, freeing, AAA, tree dump, and serialization are strictly iterative (parent-pointer walks plus heap template-owner stacks) — immune to arbitrary nesting depth.
4. **Full ABI contract verification**: Every `.asm` module must pass `sapphire check --target sysv_x64,aapcs64 --check-unemitted --std-pin --pin-safe --lint --fmt` (C ABI object with `--emit obj`).
5. **Dual-arch runtime proof**: Every milestone is verified natively on `x86_64` and under `qemu-aarch64`, plus mechanical WPT / `html5lib-tests` conformance suites, streaming/deep-nesting/PRNG fuzz (`tests/test_fuzz_stress.c`, 2,000 iterations, `x86_64 == aarch64` bit-identical), and live Espresso JS + Hypertext integration (`make test-espresso`).
6. **Opt-in features default off**: Parse error callbacks and `max_depth` caps (0 = uncapped) have zero cost when unset; declarative shadow roots are enabled for document parses and disabled by default for fragment parses.

## Build & Verification Commands
```bash
make tables        # Regenerate src/atoms_defs.hydro, src/encoding_defs.hydro, hypertext/tables.asm
make hydro         # Compile src/*.hydro -> hypertext/*.asm (reproducible)
make check         # Sapphire static contract + lint + fmt proof across ABIs (incl. lib, CLI, C ABI)
make cli           # Build build/hypertext_x64 and build/hypertext_a64
make c-api         # Build build/libhypertext.a, build/libhypertext.so, build/c_abi_a64.o
make test          # Dual-arch unit + C ABI (static/shared) + test_fuzz_stress (x64 == a64) + CLI smoke + WPT/html5lib
make test-espresso # Live Espresso JS + Hypertext integration
make bench         # Throughput (MB/s) & memory footprint (bytes/node) benchmark
```

## C ABI Quick Start (`include/hypertext.h`)
```c
ht_doc_t doc;
ht_dom_init(&doc, my_alloc, my_free, my_ctx);
uint32_t root = ht_parse_html(&doc, bytes, len, 0 /* sniff */, 1 /* scripting */);
uint64_t n = ht_serialize_html(&doc, root, buf, cap, 1);
ht_dom_reset(&doc); /* frees all arenas; call ht_dom_init again to reuse */
```
All **91 `ht_*`** functions (0 undefined symbols) are caller-storage based (no internal malloc, no globals): streaming tokenizer (`ht_tok_*`, incl. `ht_tok_insert_input` and `ht_tok_set_error_cb`), streaming tree builder (`ht_tree_*`, incl. script pause/`ht_tree_insert_input`, `ht_tree_set_max_depth`, `ht_tree_set_error_cb`, `ht_tree_set_encoding`/`ht_tree_detected_encoding`, `ht_tree_set_allow_declarative_shadow_roots`), shadow DOM (`ht_dom_attach_shadow`, `ht_dom_shadow_root`/`flags`/`host`, `ht_serialize_*_shadow`), DOM mutation/query, encoding decode, serializer/dump to fixed buffer, and `ht_parse_html` encoding-aware one-shot parse. Buffer emitters return the required byte count even when `cap` is too small (prefix up to `cap` is written).

# Hypertext

**Hypertext** is a freestanding, zero-libc, zero-global-state, dual-architecture (`x86_64` + `aarch64`) **WHATWG HTML Living Standard** engine written in [Hydro](https://github.com/sharkkhq/sapphire) and contract-proven portable [Sapphire](https://github.com/sharkkhq/sapphire) assembly.

Every engine module has **zero libc calls, zero OS syscalls, zero internal heap allocations, and zero mutable globals**. All DOM, tokenizer, parser, and arena state lives in caller-owned structs backed by caller-provided page alloc/free hooks.

## Highlights

- **Full 2026 WHATWG HTML Living Standard compliance** (verified on both `x86_64` and `aarch64`):
  - **Encoding**: All **40/40** WHATWG Encoding Standard encodings / 228 labels — BOM sniffing (UTF-8, UTF-16LE/BE), WHATWG `<meta charset>` prescan, 27 single-byte index tables, `replacement` encoding, **all 7 CJK multibyte decoders** (`GBK`, `GB18030`, `Big5`, `EUC-JP`, `Shift_JIS`, `ISO-2022-JP`, `EUC-KR`) backed by generated `hypertext/cjk_tables.asm`, and 8-byte SWAR zero-copy UTF-8/ASCII fast paths — **81/81** `html5lib-tests` encoding tests.
  - **Tokenizer (§13.2.5)**: All 84 states including Processing Instruction states, script escape states, radix-DAWG decoder for all 2,231 named character references with rollback, numeric character references, chunk-safe `\r\n` normalization, re-entrant `document.write()` insertion cursor (`tok_insert_input`), 64-bit attribute dedup Bloom filter, and guard-page-safe SSE2/NEON SIMD scanners (`hypertext/scan.asm`) — **7,046/7,046** `html5lib-tests` tokenizer tests.
  - **Tree Builder (§13.2.6 & §13.4)**: All 21 insertion modes, static `atom_flags` O(1) dispatch, cached `foreign_depth`/`template_depth`, Adoption Agency Algorithm + Noah's Ark with immutable original-token AFE snapshots, foster parenting with `Document` pre-insertion validity, SVG & MathML foreign content, `<template>` contents, quirks/limited-quirks DOCTYPE matching, `<selectedcontent>` cloning, Processing Instruction DOM nodes, `<script>` pause + re-entrant `document.write()` host integration (`HT_PARSE_STATUS_SCRIPT`, `ht_tree_insert_input`), optional Blink-style `ht_tree_set_max_depth` nesting cap (default uncapped), opt-in WHATWG §13.2.2 parse error callbacks (26 `HT_ERR_*` codes with stream byte offsets via `ht_tok_set_error_cb` / `ht_tree_set_error_cb`), live `<meta charset>` late-switch (`HT_PARSE_STATUS_ENCODING_SWITCH`, `ht_tree_set_encoding` / `ht_tree_detected_encoding`), and fragment parsing — **1,973/1,973 (100%)** WPT tree-construction tests (all 1,967 non-scripted + all 6 `scripted_*.dat` cases).
  - **Declarative Shadow DOM**: `<template shadowrootmode="open|closed">` with `shadowrootdelegatesfocus`, `shadowrootclonable`, `shadowrootserializable`, and `shadowrootslotassignment="manual"`; `ht_dom_attach_shadow`, `ht_dom_shadow_root` / `flags` / `host`; `HT_SHADOW_CLONABLE` deep-cloning in `clone_node`; and §13.3 `serializableShadowRoots` serialization via `ht_serialize_html_shadow` / `ht_serialize_fragment_shadow` (nested shadow roots; enabled for document parses, disabled by default for fragments).
  - **Serializer (§13.3)**: Zero-recursion iterative HTML & fragment serializer with SSE2/NEON escape scanners (`scan.escape_text` / `scan.escape_attr`), fixed-buffer or streaming callback sink, declarative `<template shadowrootmode>` shadow-root wrappers, + WPT `#document` tree formatter with UTF-16 code-unit attribute ordering.
  - **DOM Core Ergonomics**: Iterative `get_element_by_id` (`FLAG_HAS_ID`), `has_class` (`FLAG_HAS_CLASS`), `clone_node` (shallow/deep + `<template>` + clonable shadow roots), `text_content`, `set_text` (`MUT_TEXT`), `set_inner_html`, and mutation hooks.
- **Compact, predictable memory**:
  - `sizeof(DomNode) == 32` bytes (circular `prev_sib`, linear `next_sib`; 2 nodes per cache line), `sizeof(Attr) == 16` bytes, `sizeof(AtomEntry) == 8` bytes, `sizeof(Token) == 88` bytes, `sizeof(Tok) == 488` bytes, `sizeof(Doc) == 168` bytes, `sizeof(Parser) == 736` bytes.
  - Growable page-0 arenas start at 4 KiB nodes / 2 KiB attrs / 4 KiB strings for tiny documents and scale smoothly to 128 KiB / 64 KiB / 64 KiB pages with zero string relocation.
  - **60–65 bytes/node** total arena footprint on real WHATWG specification documents (**2.29 MB** for 34,938 nodes, **1.37 MB** for 22,737 nodes).
- **Zero recursion & fuzz-hardened**: All DOM traversals, cloning, AAA, serialization, and tree dumping are strictly iterative (`O(1)` call stack depth), verified on 10,000-deep `<div>`, 2,000-deep `<b>`, 500-deep `<template>`, and 1-byte streaming differential tests.
- **Dual-arch verification**: **100%** WPT/html5lib conformance (**81/81** encoding, **7,046/7,046** tokenizer, **1,973/1,973** tree construction incl. all 6 `scripted_*.dat`), 2,000-iteration cross-arch PRNG fuzz (`x86_64` == `aarch64` bit-identical), and live **Espresso JS + Hypertext** integration (`make test-espresso`).
- **Statically verified across ABIs**: Every `.asm` module passes `sapphire check --target sysv_x64,aapcs64 --check-unemitted --std-pin --pin-safe` with **0 contract violations and 0 findings**.
- **Universal packaging**:
  - Zero-byte-on-import Sapphire/Hydro library (`hypertext/lib.asm`)
  - Freestanding C ABI (`include/hypertext.h`, `libhypertext.a`, `libhypertext.so`, **91 `ht_*` symbols**, **0 undefined symbols**)
  - Standalone cross-OS CLI (`build/hypertext_x64`, `build/hypertext_a64`)

## Performance (`x86_64`)

Measured on real WHATWG HTML Living Standard specification pages (`gcc -O2` caller with `calloc`/`free` hooks):

| Benchmark | Throughput | Memory |
| :--- | :---: | :---: |
| Full `ht_parse_html` — `parsing.html` (862 KB, 34,938 nodes) | **193.5 MB/s** (4.56 ms) | **65 B/node** (2.29 MB) |
| Full `ht_parse_html` — `form-elements.html` (448 KB, 22,737 nodes) | **162.9 MB/s** (2.82 ms) | **60 B/node** (1.37 MB) |
| Streaming Tokenizer — `parsing.html` (46,008 tokens) | **336.6 MB/s** (2.62 ms) | — |
| `ht_serialize_html` — `parsing.html` (→ 926 KB) | **822.5 MB/s** (1.13 ms) | — |
| `ht_serialize_html` — `form-elements.html` (→ 479 KB) | **721.5 MB/s** (0.66 ms) | — |
| `ht_decode_to_doc` (UTF-8 zero-copy) — `parsing.html` / `form-elements.html` | **24.6 / 19.8 GB/s** (0.04 / 0.02 ms) | **0 B** transient |

## Repository Layout

| Path | Role |
| :--- | :--- |
| `src/dom.hydro` | DOM core: 32 B `DomNode`, 16 B `Attr`, shadow-root docfrags & flags (DSD), growable paged arenas, dynamic atom table, UTF-8 string arena, iterative tree mutations & queries |
| `src/encoding.hydro` | BOM sniff, `<meta charset>` prescan, SWAR UTF-8/ASCII zero-copy fast path, UTF-16 / single-byte / all 7 CJK multibyte decoders |
| `src/tokenizer.hydro` | 84-state streaming WHATWG §13.2.5 tokenizer wired to SSE2/NEON `scan.asm`, 64-bit attr Bloom dedup, re-entrant input insertion, opt-in §13.2.2 parse error callbacks |
| `src/tree.hydro` | 21-mode WHATWG §13.2.6 tree builder, AAA, foster parenting, SVG/MathML, `<template>`, `<selectedcontent>`, declarative shadow roots, `<script>` pause + `document.write()`, max-depth cap, live `<meta charset>` late-switch, parse error callbacks, fragment parsing |
| `src/serialize.hydro` | Iterative WHATWG §13.3 HTML serializer (buffer + callback sink, `serializableShadowRoots`) & WPT `#document` dumper |
| `src/api.hydro` | High-level one-shot parse, shadow serialization, DOM accessor, and streaming callback wrappers |
| `hypertext/rt.asm` | Portable 6-ABI indirect callback trampolines (`call1`..`call3`) |
| `hypertext/scan.asm` | Guard-page-safe SSE2 (`x86_64`) & NEON (`aarch64`) structural HTML scanners |
| `hypertext/tables.asm` | Generated radix-DAWG named entity tables, static atoms, SVG/MathML adjustments, quirks table |
| `hypertext/cjk_tables.asm` | Generated CJK index lookup tables (JIS X 0208/0212, EUC-KR, GB18030, Big5, GB18030 range) |
| `hypertext/lib.asm` | Zero-byte-on-import public Sapphire/Hydro umbrella API (`region rodata` + `region text`) |
| `hypertext/c_abi.asm`, `include/hypertext.h` | Freestanding zero-libc C ABI (`libhypertext.a` / `libhypertext.so`, **91 `ht_*` symbols**, 0 undefined) |
| `cli/hypertext.asm` | Freestanding standalone CLI (`parse`, `tree`, `tokenize`, `fragment`, `bench`) |
| `tools/gen_tables.py` | Deterministic generator for `hypertext/tables.asm`, `src/atoms_defs.hydro`, `src/encoding_defs.hydro` |
| `tools/gen_cjk_tables.py` | Deterministic generator for `hypertext/cjk_tables.asm` from WHATWG encoding index files (do not hand-edit) |
| `tests/` | Dual-arch DOM & C ABI static/shared tests, streaming/deep-nesting/PRNG fuzz (`test_fuzz_stress.c`), encoding/tokenizer/WPT conformance drivers, Espresso integration |

## Build & Verify

Requires [Sapphire](https://github.com/sharkkhq/sapphire) (`sapphire` + `hydro`):

```bash
make tables        # Regenerate src/atoms_defs.hydro, src/encoding_defs.hydro, hypertext/tables.asm
make hydro         # Compile src/*.hydro -> hypertext/*.asm (reproducible)
make check         # Static contract + lint + fmt proof across sysv_x64 and aapcs64
make cli           # Build build/hypertext_x64 and build/hypertext_a64
make c-api         # Build build/libhypertext.a, build/libhypertext.so, build/c_abi_a64.o
make test          # Dual-arch unit + C ABI (static/shared) + fuzz stress + CLI smoke + html5lib/WPT suites
make test-espresso # Live Espresso JS + Hypertext integration
make bench         # Throughput & memory footprint benchmark
```

## C ABI Quick Start

```c
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "hypertext.h"

static void *my_alloc(void *ctx, uint64_t n) { (void)ctx; return calloc(1, n ? n : 1); }
static void  my_free(void *ctx, void *p, uint64_t n) { (void)ctx; (void)n; free(p); }

int main(void) {
    ht_doc_t doc;
    ht_dom_init(&doc, my_alloc, my_free, NULL);

    const char *html = "<!doctype html><p id=greeting>Hello &amp; welcome!</p>";
    uint32_t root = ht_parse_html(&doc, (const uint8_t *)html, strlen(html), 0, 1);

    uint8_t out[4096];
    uint64_t len = ht_serialize_html(&doc, root, out, sizeof(out) - 1, 1);
    out[len] = '\0';
    puts((const char *)out);

    ht_dom_destroy(&doc);
    return 0;
}
```

Link against either the static archive or shared object:

```bash
cc -O2 -I include app.c build/libhypertext.a -o app
# or
cc -O2 -I include app.c -Lbuild -Wl,-rpath,$PWD/build -lhypertext -o app
```

## CLI Usage

```bash
./build/hypertext_x64 parse page.html               # Parse (with encoding sniff) & serialize HTML
./build/hypertext_x64 tree page.html                # Dump WPT #document tree
./build/hypertext_x64 tokenize page.html            # Stream tokens
./build/hypertext_x64 fragment div snippet.html     # Parse & serialize an HTML/svg:/math: fragment
./build/hypertext_x64 bench page.html               # Measure throughput (MB/s) & memory (bytes/node)
printf '<b>hi</b>' | ./build/hypertext_x64 parse -  # Read from stdin (or process substitution)
```

## License

MIT — see [`LICENSE`](LICENSE).

#!/usr/bin/env python3
"""
Deterministic CJK encoding index table generator for Hypertext.

Reads the 6 official WHATWG Encoding Standard index files from
`/tmp/opencode/whatwg-enc/` (or an optional directory argument) and emits
`hypertext/cjk_tables.asm` — a freestanding, zero-byte-on-import, pin-safe
Sapphire assembly module providing:
  - jis0208_cp(ptr: u32): u32
  - jis0212_cp(ptr: u32): u32
  - euckr_cp(ptr: u32): u32
  - gb18030_cp(ptr: u32): u32
  - big5_cp(ptr: u32): u32
  - gb18030_range_cp(ptr: u32): u32
"""

import os
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
DEFAULT_SRC_DIR = "/tmp/opencode/whatwg-enc"
OUT_PATH = os.path.join(ROOT, "hypertext", "cjk_tables.asm")


def parse_index_file(path):
    """Parse a WHATWG index-*.txt file into a list of (ptr, cp) pairs."""
    entries = []
    with open(path, "r", encoding="utf-8") as f:
        for line_no, raw in enumerate(f, 1):
            line = raw.strip()
            if not line or line.startswith("#"):
                continue
            parts = line.split("\t")
            if len(parts) < 2:
                raise ValueError(f"{path}:{line_no}: malformed line: {raw!r}")
            ptr = int(parts[0].strip(), 10)
            cp = int(parts[1].strip(), 16)
            entries.append((ptr, cp))
    return entries


def build_bmp_table(entries, expected_max_ptr, name):
    """Build a dense 16-bit BMP lookup table (0 = unmapped)."""
    assert entries, f"{name}: empty index"
    max_ptr = max(p for p, _ in entries)
    assert max_ptr == expected_max_ptr, (
        f"{name}: expected max_ptr={expected_max_ptr}, got {max_ptr}"
    )
    table = [0] * (expected_max_ptr + 1)
    seen = set()
    for ptr, cp in entries:
        assert 0 <= ptr <= expected_max_ptr, f"{name}: ptr out of range: {ptr}"
        assert ptr not in seen, f"{name}: duplicate ptr {ptr}"
        seen.add(ptr)
        assert 0 < cp <= 0xFFFF, f"{name}: non-BMP or zero cp 0x{cp:X} at ptr {ptr}"
        table[ptr] = cp
    return table


def build_big5_tables(entries, expected_max_ptr):
    """
    Build dense 16-bit Big5 table + 32-bit supplementary code point side table.
    Any cp > 0xFFFF is encoded as (0xD800 + supp_idx) in big5_table and stored
    verbatim in big5_supp_table[supp_idx].
    """
    assert entries, "big5: empty index"
    max_ptr = max(p for p, _ in entries)
    assert max_ptr == expected_max_ptr, (
        f"big5: expected max_ptr={expected_max_ptr}, got {max_ptr}"
    )
    table = [0] * (expected_max_ptr + 1)
    supp = []
    seen = set()
    for ptr, cp in entries:
        assert 0 <= ptr <= expected_max_ptr, f"big5: ptr out of range: {ptr}"
        assert ptr not in seen, f"big5: duplicate ptr {ptr}"
        seen.add(ptr)
        assert cp > 0, f"big5: zero cp at ptr {ptr}"
        if cp > 0xFFFF:
            supp_idx = len(supp)
            supp.append(cp)
            table[ptr] = 0xD800 + supp_idx
        else:
            assert not (0xD800 <= cp <= 0xDFFF), (
                f"big5: BMP entry in surrogate range 0x{cp:X} at ptr {ptr}"
            )
            table[ptr] = cp
    assert len(supp) <= 2048, f"big5: too many supplementary entries: {len(supp)}"
    return table, supp


def build_gb18030_ranges(entries, expected_count):
    """Build sorted parallel (ptrs, cps) arrays for GB18030 ranges."""
    assert len(entries) == expected_count, (
        f"gb18030-ranges: expected {expected_count} entries, got {len(entries)}"
    )
    ptrs = []
    cps = []
    prev_ptr = -1
    for ptr, cp in entries:
        assert ptr > prev_ptr, (
            f"gb18030-ranges: ptrs not strictly ascending ({prev_ptr} -> {ptr})"
        )
        prev_ptr = ptr
        ptrs.append(ptr)
        cps.append(cp)
    assert ptrs[0] == 0, f"gb18030-ranges: expected first ptr 0, got {ptrs[0]}"
    return ptrs, cps


def emit_words(out, label, values, per_line=12, indent_align=True):
    out.append("\talign 16" if indent_align else "align 16")
    out.append(f"{label}:")
    for i in range(0, len(values), per_line):
        chunk = ", ".join(f"0x{v:04X}" for v in values[i : i + per_line])
        out.append(f"\tword {chunk}")
    out.append("")


def emit_dwords(out, label, values, per_line=8, indent_align=True):
    out.append("\talign 16" if indent_align else "align 16")
    out.append(f"{label}:")
    for i in range(0, len(values), per_line):
        chunk = ", ".join(f"0x{v:08X}" for v in values[i : i + per_line])
        out.append(f"\tdword {chunk}")
    out.append("")


def generate(src_dir, out_path):
    jis0208 = build_bmp_table(
        parse_index_file(os.path.join(src_dir, "index-jis0208.txt")),
        11103,
        "jis0208",
    )
    jis0212 = build_bmp_table(
        parse_index_file(os.path.join(src_dir, "index-jis0212.txt")),
        7210,
        "jis0212",
    )
    euckr = build_bmp_table(
        parse_index_file(os.path.join(src_dir, "index-euc-kr.txt")),
        23749,
        "euc-kr",
    )
    gb18030 = build_bmp_table(
        parse_index_file(os.path.join(src_dir, "index-gb18030.txt")),
        23939,
        "gb18030",
    )
    big5, big5_supp = build_big5_tables(
        parse_index_file(os.path.join(src_dir, "index-big5.txt")),
        19781,
    )
    gb18030_range_ptrs, gb18030_range_cps = build_gb18030_ranges(
        parse_index_file(os.path.join(src_dir, "index-gb18030-ranges.txt")),
        207,
    )

    out = [
        "// hypertext/cjk_tables.asm — Generated WHATWG CJK encoding index tables (tools/gen_cjk_tables.py)",
        "// 0 bytes emitted on import (`region rodata, align=8` + `region text, align=16`).",
        "// Contents:",
        f"//   - JIS X 0208 index ({len(jis0208)} words)",
        f"//   - JIS X 0212 index ({len(jis0212)} words)",
        f"//   - EUC-KR index ({len(euckr)} words)",
        f"//   - GB18030 index ({len(gb18030)} words)",
        f"//   - Big5 index ({len(big5)} words + {len(big5_supp)} supplementary dwords)",
        f"//   - GB18030 ranges ({len(gb18030_range_ptrs)} pointer/code-point dword pairs)",
        "",
        "module_version 1, 0, 0",
        "",
        "region rodata, align=8",
        "",
    ]

    emit_words(out, "jis0208_table", jis0208, indent_align=False)
    emit_words(out, "jis0212_table", jis0212)
    emit_words(out, "euckr_table", euckr)
    emit_words(out, "gb18030_table", gb18030)
    emit_words(out, "big5_table", big5)
    emit_dwords(out, "big5_supp_table", big5_supp)
    emit_dwords(out, "gb18030_range_ptrs", gb18030_range_ptrs)
    emit_dwords(out, "gb18030_range_cps", gb18030_range_cps)

    out.extend(
        [
            "end",
            "",
            "// ============================================================================",
            "// Public Lookup Contracts & Hydro FFI Declarations",
            "// ============================================================================",
            "",
            "// hydro: function jis0208_cp(ptr: u32): u32",
            "contract jis0208_cp",
            "\tinputs    abi.arg0",
            "\toutputs   abi.ret0",
            "\tclobbers  abi.volatile_gp, flags",
            "\tstack_max 0",
            "\tstack_net 0",
            "end",
            "",
            "// hydro: function jis0212_cp(ptr: u32): u32",
            "contract jis0212_cp",
            "\tinputs    abi.arg0",
            "\toutputs   abi.ret0",
            "\tclobbers  abi.volatile_gp, flags",
            "\tstack_max 0",
            "\tstack_net 0",
            "end",
            "",
            "// hydro: function euckr_cp(ptr: u32): u32",
            "contract euckr_cp",
            "\tinputs    abi.arg0",
            "\toutputs   abi.ret0",
            "\tclobbers  abi.volatile_gp, flags",
            "\tstack_max 0",
            "\tstack_net 0",
            "end",
            "",
            "// hydro: function gb18030_cp(ptr: u32): u32",
            "contract gb18030_cp",
            "\tinputs    abi.arg0",
            "\toutputs   abi.ret0",
            "\tclobbers  abi.volatile_gp, flags",
            "\tstack_max 0",
            "\tstack_net 0",
            "end",
            "",
            "// hydro: function big5_cp(ptr: u32): u32",
            "contract big5_cp",
            "\tinputs    abi.arg0",
            "\toutputs   abi.ret0",
            "\tclobbers  abi.volatile_gp, flags",
            "\tstack_max 0",
            "\tstack_net 0",
            "end",
            "",
            "// hydro: function gb18030_range_cp(ptr: u32): u32",
            "contract gb18030_range_cp",
            "\tinputs    abi.arg0",
            "\toutputs   abi.ret0",
            "\tclobbers  abi.volatile_gp, flags",
            "\tstack_max 0",
            "\tstack_net 0",
            "end",
            "",
            "region text, align=16",
            "",
            f"\tJIS0208_LEN = {len(jis0208)}",
            f"\tJIS0212_LEN = {len(jis0212)}",
            f"\tEUCKR_LEN = {len(euckr)}",
            f"\tGB18030_LEN = {len(gb18030)}",
            f"\tBIG5_LEN = {len(big5)}",
            f"\tGB18030_RANGES_LAST = {len(gb18030_range_ptrs) - 1}",
            "",
            "align 4",
            "jis0208_cp:",
            "\tdo",
            "\t\tlet arg_a @ abi.arg0",
            "\t\tlet ret_a @ abi.ret0",
            "\t\tlet base @ abi.t0, tmp @ abi.t1",
            "\t\tmovi @tmp, JIS0208_LEN",
            "\t\tif arg_a >=u tmp then",
            "\t\t\tret_a = 0",
            "\t\t\tret",
            "\t\tend",
            "\t\taddr @base, jis0208_table",
            "\t\tret_a = mem16[base + arg_a * 2]",
            "\t\tret",
            "\tend",
            "align 4",
            "jis0212_cp:",
            "\tdo",
            "\t\tlet arg_a @ abi.arg0",
            "\t\tlet ret_a @ abi.ret0",
            "\t\tlet base @ abi.t0, tmp @ abi.t1",
            "\t\tmovi @tmp, JIS0212_LEN",
            "\t\tif arg_a >=u tmp then",
            "\t\t\tret_a = 0",
            "\t\t\tret",
            "\t\tend",
            "\t\taddr @base, jis0212_table",
            "\t\tret_a = mem16[base + arg_a * 2]",
            "\t\tret",
            "\tend",
            "align 4",
            "euckr_cp:",
            "\tdo",
            "\t\tlet arg_a @ abi.arg0",
            "\t\tlet ret_a @ abi.ret0",
            "\t\tlet base @ abi.t0, tmp @ abi.t1",
            "\t\tmovi @tmp, EUCKR_LEN",
            "\t\tif arg_a >=u tmp then",
            "\t\t\tret_a = 0",
            "\t\t\tret",
            "\t\tend",
            "\t\taddr @base, euckr_table",
            "\t\tret_a = mem16[base + arg_a * 2]",
            "\t\tret",
            "\tend",
            "align 4",
            "gb18030_cp:",
            "\tdo",
            "\t\tlet arg_a @ abi.arg0",
            "\t\tlet ret_a @ abi.ret0",
            "\t\tlet base @ abi.t0, tmp @ abi.t1",
            "\t\tmovi @tmp, GB18030_LEN",
            "\t\tif arg_a >=u tmp then",
            "\t\t\tret_a = 0",
            "\t\t\tret",
            "\t\tend",
            "\t\taddr @base, gb18030_table",
            "\t\tret_a = mem16[base + arg_a * 2]",
            "\t\tret",
            "\tend",
            "align 4",
            "big5_cp:",
            "\tdo",
            "\t\tlet arg_a @ abi.arg0",
            "\t\tlet ret_a @ abi.ret0",
            "\t\tlet base @ abi.t0, tmp @ abi.t1, val @ abi.arg1",
            "\t\tmovi @tmp, BIG5_LEN",
            "\t\tif arg_a >=u tmp then",
            "\t\t\tret_a = 0",
            "\t\t\tret",
            "\t\tend",
            "\t\taddr @base, big5_table",
            "\t\tval = mem16[base + arg_a * 2]",
            "\t\tmovi @tmp, 0xD800",
            "\t\tif val >=u tmp then",
            "\t\t\tmovi @tmp, 0xDFFF",
            "\t\t\tif val <=u tmp then",
            "\t\t\t\tmovi @tmp, 0xD800",
            "\t\t\t\tval -= tmp",
            "\t\t\t\taddr @base, big5_supp_table",
            "\t\t\t\tret_a = mem32[base + val * 4]",
            "\t\t\t\tret",
            "\t\t\tend",
            "\t\tend",
            "\t\tret_a = val",
            "\t\tret",
            "\tend",
            "align 4",
            "gb18030_range_cp:",
            "\tdo",
            "\t\tlet arg_a @ abi.arg0",
            "\t\tlet lo @ abi.arg1, hi @ abi.arg2, mid @ abi.arg3",
            "\t\tlet ret_a @ abi.ret0",
            "\t\tlet base @ abi.t0, tmp @ abi.t1",
            "\t\tmovi @tmp, 1237575",
            "\t\tif arg_a >u tmp then",
            "\t\t\tmovi @ret_a, 0xFFFFFFFF",
            "\t\t\tret",
            "\t\tend",
            "\t\tmovi @tmp, 39419",
            "\t\tif arg_a >u tmp then",
            "\t\t\tmovi @tmp, 189000",
            "\t\t\tif arg_a <u tmp then",
            "\t\t\t\tmovi @ret_a, 0xFFFFFFFF",
            "\t\t\t\tret",
            "\t\t\tend",
            "\t\tend",
            "\t\tmovi @tmp, 7457",
            "\t\tif arg_a == tmp then",
            "\t\t\tmovi @ret_a, 0xE7C7",
            "\t\t\tret",
            "\t\tend",
            "\t\taddr @base, gb18030_range_ptrs",
            "\t\tlo = 0",
            "\t\thi = GB18030_RANGES_LAST",
            "\t\twhile lo <u hi do",
            "\t\t\tmid = lo",
            "\t\t\tmid += hi",
            "\t\t\tmid += 1",
            "\t\t\tmid >>= 1",
            "\t\t\ttmp = mem32[base + mid * 4]",
            "\t\t\tif tmp <=u arg_a then",
            "\t\t\t\tlo = mid",
            "\t\t\telse",
            "\t\t\t\thi = mid",
            "\t\t\t\thi -= 1",
            "\t\t\tend",
            "\t\tend",
            "\t\ttmp = mem32[base + lo * 4]",
            "\t\taddr @base, gb18030_range_cps",
            "\t\tmid = mem32[base + lo * 4]",
            "\t\targ_a -= tmp",
            "\t\targ_a += mid",
            "\t\tret_a := arg_a",
            "\t\tret",
            "\tend",
            "end",
            "",
        ]
    )

    with open(out_path, "w", encoding="utf-8", newline="\n") as f:
        f.write("\n".join(out))


def main():
    src_dir = sys.argv[1] if len(sys.argv) > 1 else DEFAULT_SRC_DIR
    generate(src_dir, OUT_PATH)
    size = os.path.getsize(OUT_PATH)
    print(f"Generated {OUT_PATH} ({size} bytes)")


if __name__ == "__main__":
    main()

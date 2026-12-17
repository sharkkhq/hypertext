#!/usr/bin/env python3
"""Run WPT html5lib tree-construction .dat suites against tree_driver_x64/a64."""
import glob, os, struct, subprocess, sys

def parse_dat(raw):
    text = raw[:-1] if raw.endswith(b'\n') else raw
    lines = text.split(b'\n')
    cases = []
    data = None
    key = None
    def is_heading(line):
        s = line.strip()
        if not s.startswith(b'#'):
            return None
        h = s[1:].strip()
        return h if h else None
    def normalise(obj):
        return {k: (v[:-1] if v.endswith(b'\n') else v) for k, v in obj.items()}
    for i, line in enumerate(lines):
        line = line + (b'' if i == len(lines) - 1 else b'\n')
        heading = is_heading(line)
        if heading is not None:
            if data and (heading == b'description' or (heading == b'data' and key != b'description')):
                if key is not None and len(data.get(key, b'')) > 0:
                    data[key] = data[key][:-1]
                cases.append(normalise(data))
                data = None
            if data is None:
                data = {}
            key = heading
            data[key] = b''
        elif key is not None:
            data[key] += line
    if data:
        cases.append(normalise(data))
    return cases

def run_file(binary, cases, prefix=[]):
    proto = bytearray()
    for c in cases:
        mode, ns, tag, scripting, inp = c
        body = bytearray()
        body += struct.pack('<IIII', mode, scripting, ns, len(tag)) + tag
        body += struct.pack('<I', len(inp)) + inp
        proto += struct.pack('<I', len(body)) + body
    proto += struct.pack('<I', 0xFFFFFFFF)
    p = subprocess.run(prefix + [binary], input=bytes(proto), stdout=subprocess.PIPE, stderr=subprocess.PIPE)
    if p.returncode != 0:
        print('driver failed', binary, p.returncode, p.stderr[:300])
        return None
    out = p.stdout
    pos = 0
    dumps = []
    for _ in cases:
        if pos + 4 > len(out):
            dumps.append(b'')
            continue
        (n,) = struct.unpack_from('<I', out, pos); pos += 4
        dumps.append(out[pos:pos+n]); pos += n
    return dumps

def main():
    files = sys.argv[1:] or sorted(glob.glob('/tmp/opencode/wpt-html/html/syntax/parsing/resources/*.dat'))
    arches = [('x64', 'build/tree_driver_x64', [])]
    if os.path.exists('build/tree_driver_a64'):
        arches.append(('a64', 'build/tree_driver_a64', ['qemu-aarch64']))
    total_ok = total_n = 0
    for path in files:
        base = os.path.basename(path)
        if base.startswith('scripted_') or base in ('processing-instructions.dat',):
            # scripted_* require JS execution; processing-instructions tested separately via tokenizer/tree if supported
            pass
        raw = open(path, 'rb').read()
        raw_cases = parse_dat(raw)
        req_cases = []
        meta = []
        for c in raw_cases:
            data = c.get(b'data', b'')
            expected = c.get(b'document', b'')
            if b'description' in c:
                desc = c[b'description']
            else:
                desc = b''
            mode = 0; ns = 0; tag = b''
            if b'document-fragment' in c:
                mode = 1
                ctx = c[b'document-fragment']
                if ctx.startswith(b'svg '):
                    ns = 1; tag = ctx[4:]
                elif ctx.startswith(b'math '):
                    ns = 2; tag = ctx[5:]
                else:
                    tag = ctx
            scripting = 0 if b'script-off' in c else 1
            req_cases.append((mode, ns, tag, scripting, data))
            meta.append((desc, c.get(b'document-fragment'), expected, base))
        for aname, binary, prefix in arches:
            dumps = run_file(binary, req_cases, prefix)
            if dumps is None:
                continue
            ok = 0; fails = []
            for (desc, frag, exp, _b), got, req in zip(meta, dumps, req_cases):
                if got.endswith(b'\n'):
                    got_cmp = got[:-1]
                else:
                    got_cmp = got
                exp_cmp = exp if exp.startswith(b'#document') else (b'#document\n' + exp)
                if got_cmp == exp_cmp:
                    ok += 1
                else:
                    fails.append((desc, frag, exp, got_cmp, req))
            print(f'{aname} {base}: {ok}/{len(req_cases)} passed')
            if aname == 'x64':
                total_ok += ok; total_n += len(req_cases)
            for desc, frag, exp, got, req in fails[:5]:
                print('  FAIL', desc.decode('utf-8', 'replace')[:90], 'frag=', frag)
                print('    data=', repr(req[4][:100]))
                print('    exp=', exp[:400])
                print('    got=', got[:400])
        sys.stdout.flush()
    print(f'TOTAL x64: {total_ok}/{total_n}')

if __name__ == '__main__':
    main()

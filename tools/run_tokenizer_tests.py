#!/usr/bin/env python3
"""Run official html5lib tokenizer .test suites against tok_driver_x64/a64."""
import glob, json, os, re, struct, subprocess, sys

STATE_MAP = {
    "Data state": 0,
    "RCDATA state": 1,
    "RAWTEXT state": 2,
    "Script data state": 3,
    "PLAINTEXT state": 4,
    "CDATA section state": 69,
}

def unescape_double(s):
    return re.sub(r'\\u([0-9A-Fa-f]{4})', lambda m: chr(int(m.group(1), 16)), s)

def to_bytes(s):
    if s is None:
        return None
    return s.encode('utf-8', 'surrogatepass')

def unesc_node(x):
    if isinstance(x, str):
        return unescape_double(x)
    if isinstance(x, list):
        return [unesc_node(v) for v in x]
    if isinstance(x, dict):
        return {unesc_node(k): unesc_node(v) for k, v in x.items()}
    return x

def coalesce_chars(tokens):
    out = []
    for t in tokens:
        if t[0] == 'Character' and out and out[-1][0] == 'Character':
            out[-1] = ('Character', out[-1][1] + t[1])
        else:
            out.append(t)
    return out

def parse_response(buf, pos):
    (tcount, dlen) = struct.unpack_from('<II', buf, pos)
    pos += 8
    end = pos + dlen
    toks = []
    for _ in range(tcount):
        (kind,) = struct.unpack_from('<I', buf, pos); pos += 4
        if kind in (1, 2):
            (self_closing,) = struct.unpack_from('<I', buf, pos); pos += 4
            (nl,) = struct.unpack_from('<I', buf, pos); pos += 4
            name = buf[pos:pos+nl]; pos += nl
            (ac,) = struct.unpack_from('<I', buf, pos); pos += 4
            attrs = {}
            if kind == 1:
                for _i in range(ac):
                    (anl,) = struct.unpack_from('<I', buf, pos); pos += 4
                    an = buf[pos:pos+anl]; pos += anl
                    (avl,) = struct.unpack_from('<I', buf, pos); pos += 4
                    av = buf[pos:pos+avl]; pos += avl
                    attrs[an] = av
            if kind == 1:
                toks.append(('StartTag', name, attrs, self_closing != 0))
            else:
                toks.append(('EndTag', name))
        elif kind == 3:
            (l,) = struct.unpack_from('<I', buf, pos); pos += 4
            toks.append(('Comment', buf[pos:pos+l])); pos += l
        elif kind == 5:
            (l,) = struct.unpack_from('<I', buf, pos); pos += 4
            toks.append(('Character', buf[pos:pos+l])); pos += l
        elif kind == 4:
            def rd_str():
                nonlocal pos
                (l,) = struct.unpack_from('<I', buf, pos); pos += 4
                b = buf[pos:pos+l]; pos += l
                return b
            (hn,) = struct.unpack_from('<I', buf, pos); pos += 4
            name = rd_str() if hn else None
            (hp,) = struct.unpack_from('<I', buf, pos); pos += 4
            pub = rd_str() if hp else None
            (hs,) = struct.unpack_from('<I', buf, pos); pos += 4
            sysid = rd_str() if hs else None
            (fq,) = struct.unpack_from('<I', buf, pos); pos += 4
            toks.append(('DOCTYPE', name, pub, sysid, fq == 0))
        elif kind == 6:
            (tl,) = struct.unpack_from('<I', buf, pos); pos += 4
            target = buf[pos:pos+tl]; pos += tl
            (dl,) = struct.unpack_from('<I', buf, pos); pos += 4
            data = buf[pos:pos+dl]; pos += dl
            toks.append(('ProcessingInstruction', target, data))
        elif kind == 0:
            toks.append(('EOF',))
        else:
            raise RuntimeError(f'bad kind {kind}')
    assert pos == end, (pos, end)
    return toks, pos

def norm_expected(tok):
    k = tok[0]
    if k == 'StartTag':
        attrs = {to_bytes(a): to_bytes(v) for a, v in tok[2].items()}
        sc = bool(tok[3]) if len(tok) > 3 else False
        return ('StartTag', to_bytes(tok[1]), attrs, sc)
    if k == 'EndTag':
        return ('EndTag', to_bytes(tok[1]))
    if k == 'Character' or k == 'Comment':
        return (k, to_bytes(tok[1]))
    if k == 'DOCTYPE':
        return ('DOCTYPE', to_bytes(tok[1]), to_bytes(tok[2]), to_bytes(tok[3]), bool(tok[4]))
    if k == 'ProcessingInstruction':
        return ('ProcessingInstruction', to_bytes(tok[1]), to_bytes(tok[2]))
    return (k,)

def norm_actual(toks):
    res = []
    for t in toks:
        if t[0] == 'EOF':
            continue
        if t[0] == 'StartTag' and not t[3]:
            res.append((t[0], t[1], t[2], False))
        else:
            res.append(t)
    return coalesce_chars(res)

def build_case(test):
    inp = test['input']
    states = test.get('initialStates', ['Data state'])
    cases = []
    double = bool(test.get('doubleEscaped'))
    for st_name in states:
        st_id = STATE_MAP[st_name]
        exp = test['output']
        tin = inp
        if double:
            tin = unescape_double(tin)
            exp = unesc_node(exp)
        exp_norm = coalesce_chars([norm_expected(t) for t in exp])
        last = test.get('lastStartTag', '')
        req = bytearray()
        req += struct.pack('<I', st_id)
        lb = to_bytes(last) or b''
        req += struct.pack('<I', len(lb)) + lb
        ib = to_bytes(tin)
        req += struct.pack('<I', len(ib)) + ib
        cases.append((test.get('description', ''), req, exp_norm))
    return cases

def run(binary, all_cases, prefix=[]):
    proto = bytearray()
    for _d, req, _exp in all_cases:
        proto += struct.pack('<I', len(req)) + req
    proto += struct.pack('<I', 0xFFFFFFFF)
    p = subprocess.run(prefix + [binary], input=bytes(proto), stdout=subprocess.PIPE, stderr=subprocess.PIPE)
    if p.returncode != 0:
        print('driver failed', binary, p.returncode, p.stderr[:500])
        sys.exit(1)
    out = p.stdout
    pos = 0
    results = []
    for _ in range(len(all_cases)):
        toks, pos = parse_response(out, pos)
        results.append(norm_actual(toks))
    return results

def main():
    files = sys.argv[1:] or sorted(glob.glob('/tmp/opencode/html5lib-tests/tokenizer/*.test'))
    arches = [('x64', 'build/tok_driver_x64', [])]
    if os.path.exists('build/tok_driver_a64'):
        arches.append(('a64', 'build/tok_driver_a64', ['qemu-aarch64']))
    total_ok = total_n = 0
    for path in files:
        if path.endswith('xmlViolation.test'):
            continue
        data = json.load(open(path))
        tests = data.get('tests', [])
        all_cases = []
        for t in tests:
            all_cases.extend(build_case(t))
        for aname, binary, prefix in arches:
            got = run(binary, all_cases, prefix)
            passed = 0
            fails = []
            for (desc, req, exp), g in zip(all_cases, got):
                if g == exp:
                    passed += 1
                else:
                    fails.append((desc, exp, g))
            name = os.path.basename(path)
            print(f'{aname} {name}: {passed}/{len(all_cases)} passed')
            if aname == 'x64':
                total_ok += passed; total_n += len(all_cases)
            for desc, exp, g in fails[:6]:
                print('  FAIL', repr(desc))
                print('    exp', exp[:8] if len(exp) > 8 else exp)
                print('    got', g[:8] if len(g) > 8 else g)
        sys.stdout.flush()
    print(f'TOTAL x64: {total_ok}/{total_n}')
    if total_ok != total_n:
        sys.exit(1)

if __name__ == '__main__':
    main()

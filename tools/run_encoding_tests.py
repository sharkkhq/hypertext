import struct, subprocess, sys

def parse_dat(path):
    raw = open(path, 'rb').read()
    blocks = raw.split(b'\n\n')
    cases = []
    for blk in blocks:
        lines = blk.split(b'\n')
        data = None
        enc = None
        section = None
        for ln in lines:
            if ln == b'#data':
                section = 'data'; data = []
            elif ln == b'#encoding':
                section = 'enc'; enc = []
            elif ln == b'#errors' or ln.startswith(b'#'):
                section = None
            else:
                if section == 'data': data.append(ln)
                elif section == 'enc': enc.append(ln)
        if data is not None and enc is not None:
            cases.append((b'\n'.join(data) + b'\n', b'\n'.join(enc).decode('latin-1').strip()))
    return cases

def run(binary, cases, prefix=[]):
    inp = bytearray()
    for data, _ in cases:
        inp += struct.pack('<I', len(data))
        inp += data
    inp += struct.pack('<I', 0xFFFFFFFF)
    p = subprocess.run(prefix + [binary], input=bytes(inp), stdout=subprocess.PIPE)
    out = p.stdout
    pos = 0
    got = []
    while pos + 4 <= len(out):
        (n,) = struct.unpack_from('<I', out, pos); pos += 4
        if n == 0xFFFFFFFF: break
        name = out[pos:pos+n].decode('ascii', 'replace'); pos += n
        got.append(name)
    return got

ok_total = n_total = 0
for f in ['/tmp/opencode/html5lib-tests/encoding/tests1.dat', '/tmp/opencode/html5lib-tests/encoding/tests2.dat']:
    cases = parse_dat(f)
    for arch, binary, prefix in [('x64', 'build/enc_cli_x64', []), ('a64', 'build/enc_cli_a64', ['qemu-aarch64'])]:
        got = run(binary, cases, prefix)
        ok = 0; fails = []
        for (data, exp), g in zip(cases, got):
            if g.lower() == exp.lower(): ok += 1
            else: fails.append((data, exp, g))
        print(f'{arch} {f.split("/")[-1]}: {ok}/{len(cases)} passed')
        if arch == 'x64':
            ok_total += ok; n_total += len(cases)
        for data, exp, g in fails[:12]:
            print('  FAIL data=', repr(data[:120]), 'expected=', exp, 'got=', g)

print(f'TOTAL x64: {ok_total}/{n_total}')
if ok_total != n_total:
    sys.exit(1)

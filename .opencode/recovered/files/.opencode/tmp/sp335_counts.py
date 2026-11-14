#!/usr/bin/env python3
# SP335: compute actual KAT counts by compiling a probe that prints them.
import io, os, re, subprocess, tempfile
ROOT = '/mnt/f/AEAD'
headers = ['kat_aes.h', 'kat_aes_xts.h', 'kat_ccm.h', 'kat_chacha.h',
           'kat_eax.h', 'kat_gcm.h', 'kat_gcmsiv.h', 'kat_hkdf.h',
           'kat_ocb.h', 'kat_poly1305.h', 'kat_sha256.h', 'kat_siv.h',
           'kat_sm4.h']
# map header -> macro
macros = {}
for h in headers:
    p = os.path.join(ROOT, 'tests/vectors', h)
    s = io.open(p, encoding='utf-8', errors='replace').read()
    m = re.search(r'#define\s+([A-Z0-9_]+_COUNT)', s)
    macros[h] = m.group(1) if m else None
# build probe
lines = ['#include <stdio.h>']
for h in headers:
    lines.append('#include "vectors/%s"' % h)
lines.append('int main(void) {')
for h in headers:
    if macros[h]:
        lines.append('  printf("%s %%d\\n", (int)%s);' % (h, macros[h]))
lines.append('  return 0;')
lines.append('}')
src = '\n'.join(lines)
probe = os.path.join(ROOT, '.opencode/tmp/sp335_probe.c')
io.open(probe, 'w', encoding='utf-8', newline='\n').write(src)
r = subprocess.run(['gcc', '-I' + ROOT + '/tests', probe, '-o', ROOT + '/.opencode/tmp/sp335_probe'],
                   capture_output=True, text=True, timeout=120)
if r.returncode != 0:
    print('compile failed: %s' % r.stderr[:500])
    raise SystemExit(1)
r2 = subprocess.run([ROOT + '/.opencode/tmp/sp335_probe'], capture_output=True, text=True, timeout=60)
actual = {}
for line in r2.stdout.strip().splitlines():
    name, _, val = line.partition(' ')
    actual[name] = int(val)
# compare with recorded
idx = io.open(os.path.join(ROOT, 'tests/vectors/vectors_index.md'), encoding='utf-8', errors='replace').read()
recorded = {}
for m in re.finditer(r'\|\s*`(kat_[a-z0-9_]+\.h)`\s*\|\s*(\d+)\s*\|', idx):
    recorded[m.group(1)] = int(m.group(2))
print('%-24s %8s %8s %s' % ('header', 'actual', 'recorded', 'status'))
mismatch = 0
for h in headers:
    a = actual.get(h, -1)
    rec = recorded.get(h, -1)
    st = 'OK' if a == rec else 'MISMATCH'
    if st != 'OK':
        mismatch += 1
    print('%-24s %8d %8d %s' % (h, a, rec, st))
print()
print('mismatches: %d' % mismatch)


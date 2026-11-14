#!/usr/bin/env python3
# SP283: how does the gate count 160 when DECL misses 388 AEAD_API lines?
# The gate's DECL uses re.match on EACH line -- so multi-line declarations
# are missed. But decl_total=160. Check: are those 160 the SINGLE-LINE decls?
import io, os, re
ROOT = '/mnt/f/AEAD'
HDR = os.path.join(ROOT, 'include/aead')

DECL = re.compile(
    r'^[ \t]*(?:AEAD_API\s+)[A-Za-z_][A-Za-z0-9_ \t\*]*?\b([a-z_][a-z0-9_]*)\s*\([^;{]*\)\s*;')

single = 0
multi = 0
for fn in sorted(os.listdir(HDR)):
    if not fn.endswith('.h'):
        continue
    lines = io.open(os.path.join(HDR, fn), encoding='utf-8', errors='replace').read().splitlines()
    for line in lines:
        if 'AEAD_API' not in line:
            continue
        if DECL.match(line):
            single += 1
        else:
            multi += 1
print('single-line DECL matches: %d' % single)
print('multi-line (missed): %d' % multi)


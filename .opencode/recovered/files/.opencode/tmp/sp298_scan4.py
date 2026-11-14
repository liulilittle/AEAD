#!/usr/bin/env python3
# SP298: the gate's own print is mixed in.  Run the struct-truncation check
# standalone (no gate import).
import io, os, re
ROOT = '/mnt/f/AEAD'
HDR = os.path.join(ROOT, 'include/aead')
STRUCT = re.compile(
    r'typedef\s+struct\s*([A-Za-z_][A-Za-z0-9_]*)?\s*\{([^}]*)\}\s*([A-Za-z_][A-Za-z0-9_]*)\s*;',
    re.S)
trunc = []
for fn in sorted(os.listdir(HDR)):
    if not fn.endswith('.h'):
        continue
    text = io.open(os.path.join(HDR, fn), encoding='utf-8', errors='replace').read()
    for m in STRUCT.finditer(text):
        body = m.group(2)
        if '}' in body:
            trunc.append((fn, m.group(3)))
print('=== struct bodies with } (pre-strip): %d ===' % len(trunc))
for fn, st in trunc[:10]:
    print('  %-22s %s' % (fn, st))


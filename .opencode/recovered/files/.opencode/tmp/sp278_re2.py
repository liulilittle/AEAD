#!/usr/bin/env python3
# SP278: is aead_ed448ph_sign in the gate's hdr dict?
import io, os, re
ROOT = '/mnt/f/AEAD'
HDR = os.path.join(ROOT, 'include/aead')

DECL = re.compile(
    r'(?:AEAD_API\s+|static\s+|inline\s+|extern\s+|const\s+)*'
    r'([A-Za-z_][A-Za-z0-9_ *]*?)\s+([a-z_][a-z0-9_]*)\s*\(([^;{]*?)\)\s*;',
    re.S)

hdr = {}
for fn in sorted(os.listdir(HDR)):
    if not fn.endswith('.h'):
        continue
    t = re.sub(r'/\*.*?\*/', '', io.open(os.path.join(HDR, fn), encoding='utf-8', errors='replace').read(), flags=re.S)
    for m in DECL.finditer(t):
        hdr.setdefault(m.group(2), set()).add('sig')

print('aead_ed448ph_sign in hdr:', 'aead_ed448ph_sign' in hdr)
# Check the doc's declaration
doc = io.open(os.path.join(ROOT, 'docs/api/aead_ed448.en.md'), encoding='utf-8', errors='replace').read()
for m in DECL.finditer(doc):
    if m.group(2) == 'aead_ed448ph_sign':
        print('doc match:', repr(m.group(0)[:120]))
        break


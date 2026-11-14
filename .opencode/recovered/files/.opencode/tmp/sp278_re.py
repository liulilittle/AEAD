#!/usr/bin/env python3
# SP278: why is aead_ed448ph_sign a ghost?
import io, os, re, sys
sys.path.insert(0, '/mnt/f/AEAD/scripts')
ROOT = '/mnt/f/AEAD'
HDR = os.path.join(ROOT, 'include/aead')

DECL = re.compile(
    r'(?:AEAD_API\s+|static\s+|inline\s+|extern\s+|const\s+)*'
    r'([A-Za-z_][A-Za-z0-9_ *]*?)\s+([a-z_][a-z0-9_]*)\s*\(([^;{]*?)\)\s*;',
    re.S)

t = io.open(os.path.join(HDR, 'aead_ed448.h'), encoding='utf-8', errors='replace').read()
t = re.sub(r'/\*.*?\*/', '', t, flags=re.S)
names = set()
for m in DECL.finditer(t):
    names.add(m.group(2))
print('aead_ed448ph_sign in hdr names:', 'aead_ed448ph_sign' in names)
print('sample names:', sorted(names)[:8])


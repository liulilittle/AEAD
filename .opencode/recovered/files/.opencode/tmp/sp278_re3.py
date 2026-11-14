#!/usr/bin/env python3
# SP278: find the doc declaration that produces the ghost.
import io, os, re
ROOT = '/mnt/f/AEAD'
DECL = re.compile(
    r'(?:AEAD_API\s+|static\s+|inline\s+|extern\s+|const\s+)*'
    r'([A-Za-z_][A-Za-z0-9_ *]*?)\s+([a-z_][a-z0-9_]*)\s*\(([^;{]*?)\)\s*;',
    re.S)

doc = io.open(os.path.join(ROOT, 'docs/api/aead_ed448.en.md'), encoding='utf-8', errors='replace').read()
for m in DECL.finditer(doc):
    if m.group(2) == 'variant':
        print('variant match:', repr(m.group(0)[:200]))
        break
# Find the context around aead_ed448ph_sign
i = doc.find('aead_ed448ph_sign')
print('context:', repr(doc[max(0,i-120):i+80]))


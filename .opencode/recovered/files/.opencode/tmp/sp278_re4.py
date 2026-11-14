#!/usr/bin/env python3
# SP278: reproduce the DECL match on the doc block.
import io, os, re
ROOT = '/mnt/f/AEAD'
DECL = re.compile(
    r'(?:AEAD_API\s+|static\s+|inline\s+|extern\s+|const\s+)*'
    r'([A-Za-z_][A-Za-z0-9_ *]*?)\s+([a-z_][a-z0-9_]*)\s*\(([^;{]*?)\)\s*;',
    re.S)

doc = io.open(os.path.join(ROOT, 'docs/api/aead_ed448.en.md'), encoding='utf-8', errors='replace').read()
# Extract the code block containing aead_ed448ph_sign
lines = doc.split('\n')
i = 0
while i < len(lines):
    m = re.match(r'^\s*(```|~~~)\s*(\S*)\s*$', lines[i])
    if m:
        fence = m.group(1)
        body = []
        start = i + 1
        i += 1
        while i < len(lines) and not re.match(r'^\s*' + re.escape(fence) + r'\s*$', lines[i]):
            body.append(lines[i])
            i += 1
        block = '\n'.join(body)
        if 'aead_ed448ph_sign' in block:
            for mm in DECL.finditer(block):
                if mm.group(2) == 'variant':
                    print('variant match in block:', repr(mm.group(0)[:150]))
                    break
            # show the raw text around the match
            j = block.find('variant')
            print('block context:', repr(block[max(0,j-60):j+60]))
            break
    i += 1


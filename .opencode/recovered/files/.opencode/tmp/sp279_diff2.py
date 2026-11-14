#!/usr/bin/env python3
# SP279: show the exact code diff in block 1.
import io, os, re
ROOT = '/mnt/f/AEAD'
def fences(path):
    txt = io.open(path, encoding='utf-8', errors='replace').read()
    blocks = []
    lines = txt.split('\n')
    i = 0
    while i < len(lines):
        m = re.match(r'^\s*(```|~~~)\s*(\S*)\s*$', lines[i])
        if m:
            fence = m.group(1)
            body = []
            i += 1
            while i < len(lines) and not re.match(r'^\s*' + re.escape(fence) + r'\s*$', lines[i]):
                body.append(lines[i])
                i += 1
            blocks.append('\n'.join(body))
        i += 1
    return blocks

def code_only(block):
    b = re.sub(r'/\*.*?\*/', '', block, flags=re.S)
    out = []
    for ln in b.split('\n'):
        s = ln.strip()
        if not s or s.startswith('/*') or s.startswith('*') or s.startswith('//'):
            continue
        out.append(s)
    return out

en = fences(os.path.join(ROOT, 'docs/api/aead_tls_handshake.en.md'))
zh = fences(os.path.join(ROOT, 'docs/api/aead_tls_handshake.zh.md'))
ce, cz = code_only(en[1]), code_only(zh[1])
print('en lines:', len(ce), 'zh lines:', len(cz))
import difflib
for line in difflib.unified_diff(ce, cz, 'en', 'zh', lineterm=''):
    print(line)


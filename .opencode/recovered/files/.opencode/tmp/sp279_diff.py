#!/usr/bin/env python3
# SP279: does block 1 actually differ in CODE (comments stripped)?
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
for k in range(len(en)):
    ce, cz = code_only(en[k]), code_only(zh[k])
    if ce != cz:
        print('block %d DIFFERS in code:' % k)
        for a, b in zip(ce, cz):
            if a != b:
                print('  en:', repr(a[:70]))
                print('  zh:', repr(b[:70]))
    else:
        print('block %d identical in code' % k)


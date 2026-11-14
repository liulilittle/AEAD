#!/usr/bin/env python3
# SP279: inspect the whitelisted pair's blocks.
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

en = fences(os.path.join(ROOT, 'docs/api/aead_tls_handshake.en.md'))
zh = fences(os.path.join(ROOT, 'docs/api/aead_tls_handshake.zh.md'))
print('en blocks:', len(en), 'zh blocks:', len(zh))
for k in range(min(len(en), len(zh))):
    print('--- block %d ---' % k)
    print('en:', repr(en[k][:80]))
    print('zh:', repr(zh[k][:80]))


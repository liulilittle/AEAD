#!/usr/bin/env python3
# SP248: for each differing pair, classify: pure-comment translation (OK) vs
# structural drift (code differs).  A block is "drift" if, after removing
# comment-only lines and blank lines, the remaining code differs.
import os, re, io

ROOT = '/mnt/f/AEAD'
D = os.path.join(ROOT, 'docs/api')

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
    """Strip C comments (line and block) and blank lines; keep code tokens."""
    b = re.sub(r'/\*.*?\*/', '', block, flags=re.S)
    out = []
    for ln in b.split('\n'):
        s = ln.strip()
        if not s:
            continue
        if s.startswith('/*') or s.startswith('*'):
            continue
        if s.startswith('//'):
            continue
        out.append(s)
    return out

pairs = []
for f in sorted(os.listdir(D)):
    if f.endswith('.en.md'):
        zh = f.replace('.en.md', '.zh.md')
        if os.path.isfile(os.path.join(D, zh)):
            pairs.append((f, zh))

for en, zh in pairs:
    eb = fences(os.path.join(D, en))
    zb = fences(os.path.join(D, zh))
    for k in range(min(len(eb), len(zb))):
        ec = code_only(eb[k])
        zc = code_only(zb[k])
        if ec != zc:
            print('=== DRIFT %s block %d ===' % (en, k))
            print('  en code lines: %d, zh code lines: %d' % (len(ec), len(zc)))
            for n in range(max(len(ec), len(zc))):
                a = ec[n] if n < len(ec) else '<missing>'
                b = zc[n] if n < len(zc) else '<missing>'
                if a != b:
                    print('    en: %s' % a[:78])
                    print('    zh: %s' % b[:78])
            print()


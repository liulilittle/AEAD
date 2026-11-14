#!/usr/bin/env python3
# SP279: which blocks actually differ, and does the whitelist match exactly?
import io, os, re
ROOT = '/mnt/f/AEAD'
D = os.path.join(ROOT, 'docs/api')
WHITELIST = {'docs/api/aead_tls_handshake': {1}}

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

for f in sorted(os.listdir(D)):
    if not f.endswith('.en.md'):
        continue
    zh = f.replace('.en.md', '.zh.md')
    if not os.path.isfile(os.path.join(D, zh)):
        continue
    stem = 'docs/api/' + f[:-6]
    eb = fences(os.path.join(D, f))
    zb = fences(os.path.join(D, zh))
    if len(eb) != len(zb):
        print('%s: BLOCK COUNT MISMATCH en=%d zh=%d' % (stem, len(eb), len(zb)))
        continue
    actual = {k for k in range(len(eb)) if code_only(eb[k]) != code_only(zb[k])}
    wl = WHITELIST.get(stem, set())
    extra = wl - actual
    missing = actual - wl
    if extra:
        print('%s: whitelist entries that do NOT differ: %s' % (stem, sorted(extra)))
    if missing:
        print('%s: differing blocks NOT whitelisted: %s' % (stem, sorted(missing)))
    if actual or wl:
        print('%s: actual differing=%s whitelist=%s' % (stem, sorted(actual), sorted(wl)))


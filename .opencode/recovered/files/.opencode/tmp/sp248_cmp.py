#!/usr/bin/env python3
# SP248: extract fenced code blocks from each en/zh doc pair and compare them.
import os, re, io

ROOT = '/mnt/f/AEAD'
D = os.path.join(ROOT, 'docs/api')

def fences(path):
    """Return the list of fenced code blocks (content only, info string stripped)."""
    txt = io.open(path, encoding='utf-8', errors='replace').read()
    blocks = []
    lines = txt.split('\n')
    i = 0
    while i < len(lines):
        m = re.match(r'^\s*(```|~~~)\s*(\S*)\s*$', lines[i])
        if m:
            fence = m.group(1)
            info = m.group(2)
            body = []
            i += 1
            while i < len(lines) and not re.match(r'^\s*' + re.escape(fence) + r'\s*$', lines[i]):
                body.append(lines[i])
                i += 1
            blocks.append((info, '\n'.join(body)))
        i += 1
    return blocks

pairs = []
for f in sorted(os.listdir(D)):
    if f.endswith('.en.md'):
        zh = f.replace('.en.md', '.zh.md')
        if os.path.isfile(os.path.join(D, zh)):
            pairs.append((f, zh))
        else:
            print('MISSING zh for %s' % f)

print('=== %d en/zh pairs ===' % len(pairs))

diffs = 0
for en, zh in pairs:
    eb = fences(os.path.join(D, en))
    zb = fences(os.path.join(D, zh))
    if len(eb) != len(zb):
        print('BLOCK COUNT %s: en=%d zh=%d' % (en, len(eb), len(zb)))
        diffs += 1
        continue
    for k, ((ei, ec), (zi, zc)) in enumerate(zip(eb, zb)):
        if ei != zi:
            print('INFO %s block %d: en=%r zh=%r' % (en, k, ei, zi))
            diffs += 1
        if ec != zc:
            # show a compact diff
            el = ec.split('\n')
            zl = zc.split('\n')
            print('CONTENT %s block %d: en=%d lines zh=%d lines' % (en, k, len(el), len(zl)))
            for n in range(max(len(el), len(zl))):
                a = el[n] if n < len(el) else '<missing>'
                b = zl[n] if n < len(zl) else '<missing>'
                if a != b:
                    print('    line %d: en=%r' % (n + 1, a[:70]))
                    print('    line %d: zh=%r' % (n + 1, b[:70]))
            diffs += 1

print()
print('=== total diffs: %d ===' % diffs)


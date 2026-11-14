#!/usr/bin/env python3
# SP249: find en/zh doc pairs OUTSIDE docs/api/ -- docs/*.md and README.*.md.
import os, re, io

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

# Candidate locations: docs/*.md (top level), README.en/zh.md at root.
cands = []
for f in sorted(os.listdir(os.path.join(ROOT, 'docs'))):
    if f.endswith('.md'):
        cands.append(os.path.join(ROOT, 'docs', f))
for f in sorted(os.listdir(ROOT)):
    if f.startswith('README') and f.endswith('.md'):
        cands.append(os.path.join(ROOT, f))

print('=== candidate docs outside docs/api (%d) ===' % len(cands))
for c in cands:
    print('  ' + os.path.relpath(c, ROOT))

# Which have an en/zh partner?
print()
print('=== en/zh pairs ===')
pairs = []
for c in cands:
    rel = os.path.relpath(c, ROOT)
    if rel.endswith('.en.md'):
        zh = rel.replace('.en.md', '.zh.md')
        if os.path.isfile(os.path.join(ROOT, zh)):
            pairs.append((rel, zh))
            print('  %s  <->  %s' % (rel, zh))
        else:
            print('  %s  (no zh partner)' % rel)
    elif '.zh.' in rel or rel.endswith('zh.md'):
        en = rel.replace('.zh.md', '.en.md')
        if not os.path.isfile(os.path.join(ROOT, en)):
            print('  %s  (no en partner)' % rel)

print()
print('=== code-block comparison ===')
diffs = 0
for en, zh in pairs:
    eb = fences(os.path.join(ROOT, en))
    zb = fences(os.path.join(ROOT, zh))
    if len(eb) != len(zb):
        print('BLOCK COUNT %s: en=%d zh=%d' % (en, len(eb), len(zb)))
        diffs += 1
        continue
    for k in range(len(eb)):
        if code_only(eb[k]) != code_only(zb[k]):
            print('CODE DIFF %s block %d' % (en, k))
            diffs += 1
print('total diffs: %d' % diffs)


#!/usr/bin/env python3
# SP293: check-doc-pair-consistency.py's comparison normalises whitespace
# within a line but does it normalise across lines?  A block whose line
# BREAKS differ (but tokens are identical) is considered different.
# Check: do any en/zh pairs differ only in line breaks?
import io, os, re
ROOT = '/mnt/f/AEAD'
DOCS = os.path.join(ROOT, 'docs')
def strip_comments(t):
    return re.sub(r'/\*.*?\*/', '', t, flags=re.S)
def blocks(t):
    return [m.group(1) for m in re.finditer(r'```[a-zA-Z]*\n(.*?)```', t, re.S)]
def norm_lines(b):
    return [re.sub(r'\s+', ' ', l).strip() for l in strip_comments(b).splitlines() if l.strip()]
diffs = []
for dirpath, dirnames, filenames in os.walk(DOCS):
    dirnames[:] = [d for d in dirnames if d not in ('CMakeFiles',)]
    for fn in sorted(filenames):
        if not fn.endswith('.en.md'):
            continue
        en = os.path.join(dirpath, fn)
        zh = os.path.join(dirpath, fn[:-6] + '.zh.md')
        if not os.path.exists(zh):
            continue
        te = io.open(en, encoding='utf-8', errors='replace').read()
        tz = io.open(zh, encoding='utf-8', errors='replace').read()
        be = blocks(te)
        bz = blocks(tz)
        if len(be) != len(bz):
            continue
        for i, (a, b) in enumerate(zip(be, bz)):
            if norm_lines(a) != norm_lines(b):
                # token-level comparison
                ta = ' '.join(norm_lines(a)).split()
                tb = ' '.join(norm_lines(b)).split()
                if ta != tb:
                    diffs.append((os.path.relpath(en, ROOT), i))
print('=== pairs whose tokens differ: %d ===' % len(diffs))
for rel, i in diffs[:10]:
    print('  %-40s block %d' % (rel, i))


#!/usr/bin/env python3
# SP298: documented_files() misses docs/build/, docs/guide/, docs/api/.
# Which of those contain documented invocations?
import io, os, re
ROOT = '/mnt/f/AEAD'
DOCS = os.path.join(ROOT, 'docs')
hits = []
for dirpath, dirnames, filenames in os.walk(DOCS):
    for fn in sorted(filenames):
        if not fn.endswith('.md'):
            continue
        rel = os.path.relpath(os.path.join(dirpath, fn), ROOT)
        if rel in ('docs/PORTABILITY.md', 'docs/README.en.md', 'docs/README.zh.md',
                   'docs/build.md', 'docs/perf-floor-gate.md', 'docs/performance.md'):
            continue
        t = io.open(os.path.join(dirpath, fn), encoding='utf-8', errors='replace').read()
        t = re.sub(r'^\s*#.*$', '', t, flags=re.M)
        for m in re.finditer(r'(?:\bbash|\./)\s*(scripts/[A-Za-z0-9_.-]+\.sh)', t):
            hits.append((rel, m.group(1)))
print('=== invocations in unscanned docs: %d ===' % len(hits))
for rel, s in hits[:15]:
    print('  %-44s %s' % (rel, s))


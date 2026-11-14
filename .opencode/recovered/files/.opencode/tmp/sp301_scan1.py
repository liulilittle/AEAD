#!/usr/bin/env python3
# SP301: do docs contain '#'-commented lines that carry a documented command?
# If yes, strip_comments (r'^\s*#.*$') would drop them -- a scan blind spot.
import io, os, re
ROOT = '/mnt/f/AEAD'
DOCS = [os.path.join(ROOT, 'README.md')]
for dirpath, dirnames, filenames in os.walk(os.path.join(ROOT, 'docs')):
    for f in filenames:
        if f.endswith('.md'):
            DOCS.append(os.path.join(dirpath, f))
pat = re.compile(r'(?:\bbash|\./)\s*scripts/[A-Za-z0-9_.-]+\.sh')
hits = []
for p in DOCS:
    for i, line in enumerate(io.open(p, encoding='utf-8', errors='replace').read().splitlines()):
        if line.lstrip().startswith('#') and pat.search(line):
            hits.append((os.path.relpath(p, ROOT), i + 1, line.strip()[:100]))
print('=== #-commented lines carrying a documented command: %d ===' % len(hits))
for rel, ln, txt in hits[:20]:
    print('  %-44s %4d: %s' % (rel, ln, txt))


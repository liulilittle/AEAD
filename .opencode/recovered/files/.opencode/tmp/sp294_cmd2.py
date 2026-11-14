#!/usr/bin/env python3
# SP294: 84 docs .md files not scanned.  Do any of them contain documented
# commands (bash scripts/x.sh, --test-dir, --target)?
import io, os, re
ROOT = '/mnt/f/AEAD'
DOCS = os.path.join(ROOT, 'docs')
hits = []
for dirpath, dirnames, filenames in os.walk(DOCS):
    for fn in sorted(filenames):
        if not fn.endswith('.md'):
            continue
        rel = os.path.relpath(os.path.join(dirpath, fn), ROOT)
        if rel in ('README.md',) or rel.startswith('docs/') and '/' not in rel[5:]:
            continue  # top-level docs/*.md are scanned
        t = io.open(os.path.join(dirpath, fn), encoding='utf-8', errors='replace').read()
        t = re.sub(r'^\s*#.*$', '', t, flags=re.M)
        for m in re.finditer(r'\b(?:bash|\./)\s*(scripts/[A-Za-z0-9_.-]+\.sh)', t):
            hits.append((rel, 'script', m.group(1)))
        for m in re.finditer(r'--test-dir\s+([^\s]+)', t):
            hits.append((rel, 'test-dir', m.group(1)))
        for m in re.finditer(r'--target\s+([A-Za-z0-9_.-]+(?:\s+[A-Za-z0-9_.-]+)*)', t):
            for tg in m.group(1).split():
                if tg != '.':
                    hits.append((rel, 'target', tg))
print('=== commands in unscanned docs: %d ===' % len(hits))
for rel, kind, val in hits[:20]:
    print('  %-40s %-10s %s' % (rel, kind, val))


#!/usr/bin/env python3
# SP307: check-doc-snippets.sh compiles docs/snippets/snippet_*.
# Are snippet files referenced from docs/guide/ that live OUTSIDE docs/snippets/?
# And does the CTest doc_snippets entry actually run the script with --run?
import io, os, re
ROOT = '/mnt/f/AEAD'
print('=== snippet files referenced in docs/ ===')
refs = set()
for dirpath, dirnames, filenames in os.walk(os.path.join(ROOT, 'docs')):
    for f in filenames:
        if not f.endswith('.md'):
            continue
        p = os.path.join(dirpath, f)
        t = io.open(p, encoding='utf-8', errors='replace').read()
        for m in re.finditer(r'(snippet_[a-z0-9_]+\.(?:c|cpp))', t):
            refs.add((os.path.relpath(p, ROOT), m.group(1)))
for rel, sn in sorted(refs):
    print('  %-44s %s' % (rel, sn))
print()
print('=== snippet files present ===')
sd = os.path.join(ROOT, 'docs/snippets')
present = set(os.listdir(sd)) if os.path.isdir(sd) else set()
for f in sorted(present):
    print('  ' + f)
print()
missing = set(sn for _, sn in refs) - present
print('=== referenced but missing: %d ===' % len(missing))
for m in sorted(missing):
    print('  ' + m)


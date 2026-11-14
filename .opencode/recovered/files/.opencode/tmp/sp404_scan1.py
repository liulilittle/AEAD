#!/usr/bin/env python3
# SP404: check aead_poison_check usage in src/ (excluding build mirrors).
import io, os, re
ROOT = '/mnt/f/AEAD'
SKIP = {'build', '.opencode', '.git', 'node_modules'}

hits = []
for root, dirs, files in os.walk(os.path.join(ROOT, 'src')):
    dirs[:] = [d for d in dirs if d not in SKIP]
    for f in files:
        if not f.endswith(('.c', '.h')):
            continue
        p = os.path.join(root, f)
        s = io.open(p, encoding='utf-8', errors='replace').read()
        for m in re.finditer(r'aead_poison_check', s):
            rel = p.replace(ROOT + '/', '')
            line = s[:m.start()].count('\n') + 1
            hits.append((rel, line))

print('aead_poison_check refs in src/: %d' % len(hits))
for rel, line in hits:
    print('  %s:%d' % (rel, line))

# check if it is used in any test file
test_hits = []
for root, dirs, files in os.walk(os.path.join(ROOT, 'tests')):
    dirs[:] = [d for d in dirs if d not in SKIP]
    for f in files:
        if not f.endswith(('.c', '.h')):
            continue
        p = os.path.join(root, f)
        s = io.open(p, encoding='utf-8', errors='replace').read()
        if 'aead_poison_check' in s:
            test_hits.append(p.replace(ROOT + '/', ''))
print('tests refs: %d %s' % (len(test_hits), test_hits))


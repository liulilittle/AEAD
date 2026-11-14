#!/usr/bin/env python3
# SP387b: aead_memxor references across the repo.
import io, os, re
ROOT = '/mnt/f/AEAD'
SKIP = {'.git', 'tmp', 'build', 'node_modules'}

hits = []
for root, dirs, files in os.walk(ROOT):
    dirs[:] = [d for d in dirs if d not in SKIP]
    for f in files:
        if not f.endswith(('.c', '.h', '.py', '.sh', '.md', '.txt', '.cmake', '.json')):
            continue
        p = os.path.join(root, f)
        try:
            s = io.open(p, encoding='utf-8', errors='replace').read()
        except Exception:
            continue
        for m in re.finditer(r'aead_memxor', s):
            rel = p.replace(ROOT + '/', '')
            line = s[:m.start()].count('\n') + 1
            ctx = s.split('\n')[line - 1].strip()
            hits.append((rel, line, ctx))

out = []
out.append('aead_memxor references: %d' % len(hits))
for rel, line, ctx in hits:
    out.append('  %-40s:%-5d %s' % (rel, line, ctx[:100]))
io.open('/mnt/f/AEAD/build/sp387_refs.txt', 'w', encoding='utf-8').write('\n'.join(out))
print('\n'.join(out))


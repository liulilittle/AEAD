#!/usr/bin/env python3
# SP387: check if aead_memxor is referenced anywhere (tests, headers, docs).
import io, os, re
ROOT = '/mnt/f/AEAD'

targets = []
for root, dirs, files in os.walk(ROOT):
    # skip .git, build artifacts noise, but keep src/tests/build scripts
    if any(seg in root for seg in ['.git', '.opencode/tmp', 'build/', 'build\\']):
        continue
    for f in files:
        if f.endswith(('.c', '.h', '.py', '.sh', '.md', '.txt', '.cmake', '.json')):
            targets.append(os.path.join(root, f))

hits = []
for p in targets:
    try:
        s = io.open(p, encoding='utf-8', errors='replace').read()
    except Exception:
        continue
    for m in re.finditer(r'aead_memxor', s):
        rel = p.replace(ROOT + '\\', '').replace(ROOT + '/', '')
        line = s[:m.start()].count('\n') + 1
        ctx = s.split('\n')[line - 1].strip()
        hits.append((rel, line, ctx))

print('aead_memxor references: %d' % len(hits))
for rel, line, ctx in hits:
    print('  %-40s:%-5d %s' % (rel, line, ctx[:90]))


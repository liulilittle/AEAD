#!/usr/bin/env python3
# SP429b: locate aead_neon_ops definition anywhere in src/.
import io, os, re
ROOT = '/mnt/f/AEAD'
src_dir = os.path.join(ROOT, 'src')
for root, dirs, files in os.walk(src_dir):
    for f in files:
        if not f.endswith(('.c', '.h')):
            continue
        p = os.path.join(root, f)
        s = io.open(p, encoding='utf-8', errors='replace').read()
        for m in re.finditer(r'aead_neon_ops', s):
            rel = p.replace(ROOT + '/', '')
            line = s[:m.start()].count('\n') + 1
            ctx = s.split('\n')[line - 1].strip()
            print('%-40s:%-5d %s' % (rel, line, ctx[:80]))


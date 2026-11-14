#!/usr/bin/env python3
# SP422b: locate selftest_all (grep may have failed on multi-symbol).
import io, os, re
ROOT = '/mnt/f/AEAD'
src_dir = os.path.join(ROOT, 'src')
include_dir = os.path.join(ROOT, 'include')

for base in [src_dir, include_dir]:
    for root, dirs, files in os.walk(base):
        for f in files:
            if not f.endswith(('.c', '.h')):
                continue
            p = os.path.join(root, f)
            s = io.open(p, encoding='utf-8', errors='replace').read()
            for m in re.finditer(r'(aead_\w*selftest\w*)\s*\(', s):
                rel = p.replace(ROOT + '/', '')
                line = s[:m.start()].count('\n') + 1
                print('%-40s:%-5d %s' % (rel, line, m.group(1)))


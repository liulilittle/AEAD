#!/usr/bin/env python3
# SP308: find a key judgement to mutate (search src/ and tests/).
import io, os, re
ROOT = '/mnt/f/AEAD'
hits = []
for base in ['src', 'tests']:
    for dirpath, dirnames, filenames in os.walk(os.path.join(ROOT, base)):
        for fn in filenames:
            if not fn.endswith(('.c', '.h', '.cpp')):
                continue
            p = os.path.join(dirpath, fn)
            s = io.open(p, encoding='utf-8', errors='replace').read()
            for pat in ['memcmp', 'constant_time', 'timing', 'ct_eq']:
                if pat in s:
                    hits.append((os.path.relpath(p, ROOT), pat))
                    break
print('=== files with a candidate pattern: %d ===' % len(hits))
for rel, pat in hits[:15]:
    print('  %-40s %s' % (rel, pat))


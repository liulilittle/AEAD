#!/usr/bin/env python3
# SP311: inspect aead_ct_memcmp's actual diff construction.
import io, os
ROOT = '/mnt/f/AEAD'
for base in ['src', 'include']:
    for dirpath, dirnames, filenames in os.walk(os.path.join(ROOT, base)):
        for fn in filenames:
            if not fn.endswith(('.c', '.h')):
                continue
            p = os.path.join(dirpath, fn)
            s = io.open(p, encoding='utf-8', errors='replace').read()
            if 'aead_ct_memcmp' in s and 'diff' in s:
                i = s.find('aead_ct_memcmp')
                print('=== %s ===' % os.path.relpath(p, ROOT))
                print(s[max(0, i - 100):i + 700])
                print()


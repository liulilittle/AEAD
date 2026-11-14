#!/usr/bin/env python3
# SP442c: find full status enum (may be in a different header or with comments).
import io, os, re
ROOT = '/mnt/f/AEAD'
SKIP = {'.opencode', 'build', '.git'}

for root, dirs, files in os.walk(os.path.join(ROOT, 'include')):
    dirs[:] = [d for d in dirs if d not in SKIP]
    for f in files:
        if not f.endswith('.h'):
            continue
        p = os.path.join(root, f)
        s = io.open(p, encoding='utf-8', errors='replace').read()
        if 'AEAD_ERR_INVALID_ARG' in s and 'AEAD_OK' in s:
            # extract all AEAD_... = N
            sts = re.findall(r'(AEAD_(?:OK|ERR_\w+))\s*=\s*(\d+)', s)
            if len(sts) > 1:
                print('=== %s (%d) ===' % (p.replace(ROOT + '/', ''), len(sts)))
                for i, (n, v) in enumerate(sts):
                    print('%2d. %-32s = %s' % (i, n, v))
                print()


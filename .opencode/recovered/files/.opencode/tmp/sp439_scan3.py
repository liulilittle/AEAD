#!/usr/bin/env python3
# SP439c: locate remaining cipher constants.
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
        for pat in ['AEAD_CHACHA20_BLOCK_SIZE', 'AEAD_SM4_KEY_SIZE',
                    'AEAD_CHACHA20_KEY_SIZE', 'AEAD_BLOCK_BYTES']:
            for mm in re.finditer(r'#define\s+%s\s+([^\n]+)' % pat, s):
                print('%s: %s = %s' % (p.replace(ROOT + '/', ''), pat, mm.group(1).strip()))


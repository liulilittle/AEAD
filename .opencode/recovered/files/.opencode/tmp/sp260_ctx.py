#!/usr/bin/env python3
# SP260: show the CONTEXT of each unused public macro so it can be judged.
import os, re, io

ROOT = '/mnt/f/AEAD'
INC = os.path.join(ROOT, 'include/aead')

NAMES = ['AEAD_AES_BCAST_BYTES', 'AEAD_ARIA_KEY_PAD_BYTES', 'AEAD_ARIA_MAX_KEY_SIZE',
         'AEAD_HKDF_MAX_OUT_BYTES', 'AEAD_HMAC_CTX_ALIGN',
         'AEAD_POLY1305_KEY_BYTES', 'AEAD_POLY1305_TAG_BYTES',
         'AEAD_TLS13_SCHEDULE_ALIGN', 'AEAD_TLS_HRR_RANDOM_BYTES',
         'AEAD_TLS_HS_MSG_HELLO_REQUEST']

for name in NAMES:
    print('=== %s ===' % name)
    for f in sorted(os.listdir(INC)):
        if not f.endswith('.h'):
            continue
        p = os.path.join(INC, f)
        lines = io.open(p, encoding='utf-8', errors='replace').read().split('\n')
        for i, ln in enumerate(lines):
            if re.match(r'#\s*define\s+%s\s' % re.escape(name), ln):
                # show the 3 lines before (the comment block, if any)
                lo = max(0, i - 4)
                for j in range(lo, i):
                    if lines[j].strip():
                        print('    %d: %s' % (j + 1, lines[j][:88]))
                print('  > %d: %s' % (i + 1, ln[:88]))
                # is it inside an #if / #ifdef block?
                depth = 0
                for j in range(i - 1, -1, -1):
                    s = lines[j].strip()
                    if s.startswith('#if'):
                        depth += 1
                        if depth == 1:
                            print('    (inside %s at line %d)' % (s[:60], j + 1))
                            break
                    elif s.startswith('#endif'):
                        depth -= 1
    print()


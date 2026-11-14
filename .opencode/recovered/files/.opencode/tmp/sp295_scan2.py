#!/usr/bin/env python3
# SP295: 3 multi-line comments in enum bodies.  Does split_members() mishandle
# them?  It splits per line, so a multi-line comment's continuation lines are
# treated as member lines.  Check whether the continuation lines contain a
# member-like token (which would be miscounted or misreported).
import io, os, re
ROOT = '/mnt/f/AEAD'
HDR = os.path.join(ROOT, 'include/aead')
ENUM = re.compile(
    r'typedef\s+enum\s*([A-Za-z_][A-Za-z0-9_]*)?\s*\{([^}]*)\}\s*([A-Za-z_][A-Za-z0-9_]*)\s*;',
    re.S)
for fn, st in [('aead_common.h', 'aead_backend'),
               ('aead_x509.h', 'aead_x509_sig_alg'),
               ('aead_x509.h', 'aead_x509_key_type')]:
    text = io.open(os.path.join(HDR, fn), encoding='utf-8', errors='replace').read()
    for m in ENUM.finditer(text):
        if m.group(3) != st:
            continue
        body = m.group(2)
        lines = body.splitlines()
        print('=== %s :: %s ===' % (fn, st))
        for i, line in enumerate(lines):
            if '/*' in line and '*/' not in line:
                for k in range(i, min(i + 5, len(lines))):
                    print('%4d: %s' % (k, lines[k][:80))
                break
        print()


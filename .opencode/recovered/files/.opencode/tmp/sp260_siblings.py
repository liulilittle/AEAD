#!/usr/bin/env python3
# SP260: are these macros the kind of thing a CALLER needs?  Check whether a
# sibling macro in the same group IS used -- if the group is used but this one
# is not, it may be a genuine omission; if the whole group is unused, it is
# likely intentional API surface.
import os, re, io

ROOT = '/mnt/f/AEAD'
INC = os.path.join(ROOT, 'include/aead')

CASES = {
    'AEAD_AES_BCAST_BYTES': 'aead_common.h',
    'AEAD_ARIA_KEY_PAD_BYTES': 'aead_aria.h',
    'AEAD_ARIA_MAX_KEY_SIZE': 'aead_aria.h',
    'AEAD_HKDF_MAX_OUT_BYTES': 'aead_kdf.h',
    'AEAD_HMAC_CTX_ALIGN': 'aead_kdf.h',
    'AEAD_POLY1305_KEY_BYTES': 'aead_common.h',
    'AEAD_POLY1305_TAG_BYTES': 'aead_common.h',
    'AEAD_TLS13_SCHEDULE_ALIGN': 'aead_kdf.h',
    'AEAD_TLS_HRR_RANDOM_BYTES': 'aead_tls_ext.h',
    'AEAD_TLS_HS_MSG_HELLO_REQUEST': 'aead_tls_handshake.h',
}

# collect all usage outside headers
usage = {}
for base in ['src', 'tests', 'bench', 'docs', 'scripts']:
    for dirpath, dirnames, filenames in os.walk(os.path.join(ROOT, base)):
        dirnames[:] = [d for d in dirnames if d not in ('CMakeFiles', '.git', 'backups')]
        for fn in filenames:
            if not fn.endswith(('.c', '.cpp', '.h', '.hpp', '.md', '.sh', '.py')):
                continue
            p = os.path.join(dirpath, fn)
            try:
                t = io.open(p, encoding='utf-8', errors='replace').read()
            except Exception:
                continue
            for name in CASES:
                if re.search(r'\b%s\b' % re.escape(name), t):
                    usage.setdefault(name, set()).add(os.path.relpath(p, ROOT))

# For each macro, list SIBLINGS in the same header that ARE used.
for name, hdr in CASES.items():
    print('=== %s (%s) ===' % (name, hdr))
    txt = io.open(os.path.join(INC, hdr), encoding='utf-8', errors='replace').read()
    siblings = set(re.findall(r'#\s*define\s+(AEAD_[A-Za-z0-9_]+)', txt))
    used_sibs = sorted(s for s in siblings if s in usage and s != name)
    print('  used siblings: %s' % (used_sibs[:6] if used_sibs else 'NONE'))
    print('  this macro used: %s' % (sorted(usage.get(name, []))[:3] or 'no'))


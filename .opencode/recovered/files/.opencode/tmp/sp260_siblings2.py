#!/usr/bin/env python3
# SP260: for each unused macro, are its SIBLINGS in the same header used?
# If siblings are used but this one is not, that is a signal.
import os, re, io

ROOT = '/mnt/f/AEAD'
INC = os.path.join(ROOT, 'include/aead')

CASES = ['AEAD_AES_BCAST_BYTES', 'AEAD_ARIA_KEY_PAD_BYTES', 'AEAD_ARIA_MAX_KEY_SIZE',
         'AEAD_HKDF_MAX_OUT_BYTES', 'AEAD_HMAC_CTX_ALIGN',
         'AEAD_POLY1305_KEY_BYTES', 'AEAD_POLY1305_TAG_BYTES',
         'AEAD_TLS13_SCHEDULE_ALIGN', 'AEAD_TLS_HRR_RANDOM_BYTES',
         'AEAD_TLS_HS_MSG_HELLO_REQUEST']

# every macro defined in every header
all_macros = set()
hdr_of = {}
for f in sorted(os.listdir(INC)):
    if not f.endswith('.h'):
        continue
    txt = io.open(os.path.join(INC, f), encoding='utf-8', errors='replace').read()
    for m in re.finditer(r'#\s*define\s+(AEAD_[A-Za-z0-9_]+)', txt):
        all_macros.add(m.group(1))
        hdr_of[m.group(1)] = f

# usage of every macro outside its own header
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
            for name in all_macros:
                if re.search(r'\b%s\b' % re.escape(name), t):
                    usage.setdefault(name, set()).add(os.path.relpath(p, ROOT))

for name in CASES:
    hdr = hdr_of.get(name)
    sibs = [m for m in all_macros if hdr_of.get(m) == hdr and m != name]
    used_sibs = sorted(s for s in sibs if s in usage)
    print('=== %s (%s) ===' % (name, hdr))
    print('  siblings: %d, used siblings: %d' % (len(sibs), len(used_sibs)))
    print('  examples of USED siblings: %s' % used_sibs[:5])


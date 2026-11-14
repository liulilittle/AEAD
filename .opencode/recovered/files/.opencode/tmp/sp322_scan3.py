#!/usr/bin/env python3
# SP322: find where the library enforces a minimum TLS version (rejection).
import io, os, re, glob
ROOT = '/mnt/f/AEAD'
for p in glob.glob(os.path.join(ROOT, 'src/modes/aead_tls*.c')) + \
         glob.glob(os.path.join(ROOT, 'include/aead/aead_tls*.h')):
    s = io.open(p, encoding='utf-8', errors='replace').read()
    for i, line in enumerate(s.splitlines()):
        if re.search(r'(AEAD_TLS_VERSION|version.*<|version.*>|too old|unsupported.*version|version.*unsupported)', line, re.I):
            print('  %-44s %4d: %s' % (os.path.relpath(p, ROOT), i + 1, line.strip()[:95]))


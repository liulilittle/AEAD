#!/usr/bin/env python3
# SP325: find the X.509 <-> TLS integration points.
import io, os, re, glob
ROOT = '/mnt/f/AEAD'
print('=== X.509 APIs used by TLS code ===')
for p in glob.glob(os.path.join(ROOT, 'src/modes/aead_tls*.c')):
    s = io.open(p, encoding='utf-8', errors='replace').read()
    for i, line in enumerate(s.splitlines()):
        if re.search(r'aead_x509_\w+', line):
            print('  %-44s %4d: %s' % (os.path.relpath(p, ROOT), i + 1, line.strip()[:95]))


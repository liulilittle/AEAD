#!/usr/bin/env python3
# SP326: check certificate revocation (CRL/OCSP) support.
import io, os, re, glob
ROOT = '/mnt/f/AEAD'
print('=== revocation-related identifiers ===')
for base in ['include', 'src', 'tests']:
    for p in glob.glob(os.path.join(ROOT, base, '**/*.h'), recursive=True) + \
             glob.glob(os.path.join(ROOT, base, '**/*.c'), recursive=True):
        s = io.open(p, encoding='utf-8', errors='replace').read()
        for i, line in enumerate(s.splitlines()):
            if re.search(r'(crl|ocsp|revoc)', line, re.I):
                print('  %-44s %4d: %s' % (os.path.relpath(p, ROOT), i + 1, line.strip()[:90]))


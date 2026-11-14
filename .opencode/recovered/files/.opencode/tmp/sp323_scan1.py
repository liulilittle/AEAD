#!/usr/bin/env python3
# SP323: check for obsolete TLS suites (RC4/3DES/DES) and their handling.
import io, os, re, glob
ROOT = '/mnt/f/AEAD'
print('=== obsolete suite references ===')
for p in glob.glob(os.path.join(ROOT, 'include/**/*.h'), recursive=True) + \
         glob.glob(os.path.join(ROOT, 'src/**/*.c'), recursive=True):
    s = io.open(p, encoding='utf-8', errors='replace').read()
    base = os.path.basename(p)
    if 'rc4' in base.lower() or 'des' in base.lower() or 'rc2' in base.lower():
        print('  FILE: ' + os.path.relpath(p, ROOT))
    for i, line in enumerate(s.splitlines()):
        if re.search(r'(RC4|3DES|DES-CBC|RC2)', line) and 'suite' in line.lower():
            print('  %-44s %4d: %s' % (os.path.relpath(p, ROOT), i + 1, line.strip()[:90]))


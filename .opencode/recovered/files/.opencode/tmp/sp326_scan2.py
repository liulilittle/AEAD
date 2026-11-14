#!/usr/bin/env python3
# SP326: check hostname (SAN/CN) matching support.
import io, os, re, glob
ROOT = '/mnt/f/AEAD'
print('=== hostname/SAN/CN matching ===')
for base in ['include', 'src', 'tests']:
    for p in glob.glob(os.path.join(ROOT, base, '**/*.h'), recursive=True) + \
             glob.glob(os.path.join(ROOT, base, '**/*.c'), recursive=True):
        s = io.open(p, encoding='utf-8', errors='replace').read()
        if 'x509' in os.path.basename(p).lower() or 'x509' in s.lower():
            for i, line in enumerate(s.splitlines()):
                if re.search(r'(check_host|hostname|SAN|subject_alt|common_name|\bCN\b)', line, re.I):
                    print('  %-44s %4d: %s' % (os.path.relpath(p, ROOT), i + 1, line.strip()[:90]))


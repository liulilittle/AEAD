#!/usr/bin/env python3
# SP325: search all source for x509 usage in TLS paths.
import io, os, re, glob
ROOT = '/mnt/f/AEAD'
for base in ['src', 'tests']:
    for p in glob.glob(os.path.join(ROOT, base, '**/*.c'), recursive=True):
        s = io.open(p, encoding='utf-8', errors='replace').read()
        if 'x509' in s.lower() and 'tls' in s.lower():
            hits = [l for l in s.splitlines() if 'x509' in l.lower() and 'tls' in l.lower()]
            if hits:
                print('=== %s ===' % os.path.relpath(p, ROOT))
                for h in hits[:4]:
                    print('  ' + h.strip()[:95])


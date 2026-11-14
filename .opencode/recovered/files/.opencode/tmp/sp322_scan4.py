#!/usr/bin/env python3
# SP322: find tests that exercise version handling / rejection.
import io, os, re, glob
ROOT = '/mnt/f/AEAD'
for p in glob.glob(os.path.join(ROOT, 'tests/**/*.c'), recursive=True):
    s = io.open(p, encoding='utf-8', errors='replace').read()
    if 'tls' in os.path.basename(p).lower() or 'tls' in s.lower():
        for i, line in enumerate(s.splitlines()):
            if re.search(r'(TLS1_0|TLS1_1|TLS1_2|TLS1_3|SSL3|version)', line) and \
               re.search(r'(check|assert|reject|refus|invalid|support)', line, re.I):
                print('  %-44s %4d: %s' % (os.path.relpath(p, ROOT), i + 1, line.strip()[:95]))
                break


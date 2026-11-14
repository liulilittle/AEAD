#!/usr/bin/env python3
# SP327: check aead_x509_check_host test coverage (RFC 6125 wildcard bounds).
import io, os, re, glob
ROOT = '/mnt/f/AEAD'
for p in glob.glob(os.path.join(ROOT, 'tests/**/*.c'), recursive=True):
    s = io.open(p, encoding='utf-8', errors='replace').read()
    if 'check_host' in s or 'hostname_matches' in s:
        print('=== %s ===' % os.path.relpath(p, ROOT))
        for i, line in enumerate(s.splitlines()):
            if re.search(r'(check_host|hostname_matches|HOSTNAME_MISMATCH|wildcard|\*\.)', line):
                print('  %4d: %s' % (i + 1, line.strip()[:95]))


#!/usr/bin/env python3
# SP322: find the TLS version policy enforcement (min/max version).
import io, os, re, glob
ROOT = '/mnt/f/AEAD'
for base in ['src', 'include']:
    for p in glob.glob(os.path.join(ROOT, base, '**/*.c'), recursive=True) + \
             glob.glob(os.path.join(ROOT, base, '**/*.h'), recursive=True):
        s = io.open(p, encoding='utf-8', errors='replace').read()
        if 'tls' in os.path.basename(p).lower() and ('version' in s.lower() or 'TLS1' in s):
            for i, line in enumerate(s.splitlines()):
                if re.search(r'(min.*version|max.*version|version.*min|version.*max|TLS10|TLS11|TLS 1\.0|TLS 1\.1|reject|refuse)', line, re.I):
                    print('  %-44s %4d: %s' % (os.path.relpath(p, ROOT), i + 1, line.strip()[:95]))


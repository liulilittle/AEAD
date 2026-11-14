#!/usr/bin/env python3
# SP322: check TLS version policy -- is TLS 1.0/1.1 disabled/rejected?
import io, os, re, glob
ROOT = '/mnt/f/AEAD'
print('=== version policy in headers ===')
for p in glob.glob(os.path.join(ROOT, 'include/**/*.h'), recursive=True):
    s = io.open(p, encoding='utf-8', errors='replace').read()
    for m in re.finditer(r'(TLS1[._]?\d|TLS 1\.\d|version.*policy|AEAD_TLS_.*VERSION)', s):
        i = m.start()
        line_start = s.rfind('\n', 0, i) + 1
        line_end = s.find('\n', i)
        print('  %-40s %s' % (os.path.relpath(p, ROOT), s[line_start:line_end].strip()[:90]))
        break


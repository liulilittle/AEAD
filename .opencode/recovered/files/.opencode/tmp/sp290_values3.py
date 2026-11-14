#!/usr/bin/env python3
# SP290: 1 multi-line macro value in headers: AEAD_VERSION_NUMBER.
# Does any doc inline it?  If so, the gate compares only the first line
# (truncated) -> false mismatch or false pass?
import io, os, re
ROOT = '/mnt/f/AEAD'
D = os.path.join(ROOT, 'docs/api')
for f in sorted(os.listdir(D)):
    if not f.endswith('.md'):
        continue
    txt = io.open(os.path.join(D, f), encoding='utf-8', errors='replace').read()
    if 'AEAD_VERSION_NUMBER' in txt:
        for m in re.finditer(r'#\s*define\s+AEAD_VERSION_NUMBER\s+([^\n]+)', txt):
            print('%s :: %r' % (f, m.group(1).strip()[:60]))
print('--- header value ---')
INC = os.path.join(ROOT, 'include/aead')
txt = io.open(os.path.join(INC, 'aead_version.h'), encoding='utf-8', errors='replace').read()
for m in re.finditer(r'#\s*define\s+AEAD_VERSION_NUMBER\s+([^\n]+)', txt):
    print(repr(m.group(1).strip()[:60]))


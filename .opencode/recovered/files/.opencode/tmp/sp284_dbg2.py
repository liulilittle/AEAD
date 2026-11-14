#!/usr/bin/env python3
# SP284: trace the detached check for line 499.
import io, os, re
ROOT = '/mnt/f/AEAD'
DECL = re.compile(
    r'^[ \t]*(?:AEAD_API\s+)[A-Za-z_][A-Za-z0-9_ \t\*]*?\b([a-z_][a-z0-9_]*)\s*\([^;{]*\)\s*;',
    re.M)
raw = io.open(os.path.join(ROOT, 'include/aead/aead_kdf.h'), encoding='utf-8', errors='replace').read()
lines = raw.splitlines()
text = '\n'.join(lines)
for m in DECL.finditer(text):
    start = text.count('\n', 0, m.start())
    if start + 1 == 499:
        print('start (0-based):', start)
        print('lines[start-1]:', repr(lines[start - 1]))
        print('lines[start-2]:', repr(lines[start - 2]))
        print('lines[start-3]:', repr(lines[start - 3]))


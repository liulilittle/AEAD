#!/usr/bin/env python3
# SP284: what does DECL match near line 479?
import io, os, re
ROOT = '/mnt/f/AEAD'
DECL = re.compile(
    r'^[ \t]*(?:AEAD_API\s+)[A-Za-z_][A-Za-z0-9_ \t\*]*?\b([a-z_][a-z0-9_]*)\s*\([^;{]*\)\s*;',
    re.M)
t = io.open(os.path.join(ROOT, 'include/aead/aead_kdf.h'), encoding='utf-8', errors='replace').read()
text = t
for m in DECL.finditer(text):
    start = text.count('\n', 0, m.start())
    if 470 <= start <= 500:
        print('match at line %d: %s' % (start + 1, repr(m.group(0)[:60])))


#!/usr/bin/env python3
# SP287: does DECL match inside comments in the headers?  A comment that
# contains a declaration-looking line (e.g. "AEAD_API void foo(int a);")
# would be counted as a real declaration.
import io, os, re

ROOT = '/mnt/f/AEAD'
HDR = os.path.join(ROOT, 'include/aead')

DECL = re.compile(
    r'^[ \t]*(?:AEAD_API\s+)[A-Za-z_][A-Za-z0-9_ \t\*]*?\b([a-z_][a-z0-9_]*)\s*\([^;{]*\)\s*;',
    re.M)

hits = []
for fn in sorted(os.listdir(HDR)):
    if not fn.endswith('.h'):
        continue
    p = os.path.join(HDR, fn)
    text = io.open(p, encoding='utf-8', errors='replace').read()
    lines = text.splitlines()
    for m in DECL.finditer(text):
        ln = text.count('\n', 0, m.start())
        # Is this line inside a comment block?
        in_comment = False
        for k in range(ln - 1, -1, -1):
            s = lines[k]
            if '*/' in s:
                break
            if '/*' in s:
                in_comment = True
                break
        if in_comment:
            hits.append((fn, ln + 1, lines[ln].strip()[:80]))

print('=== DECL matches inside comments: %d ===' % len(hits))
for fn, ln, s in hits[:20]:
    print('  %-30s line %-5d %s' % (fn, ln, s))


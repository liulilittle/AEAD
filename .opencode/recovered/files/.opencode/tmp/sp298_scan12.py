#!/usr/bin/env python3
# SP298: 0 multi-line /* */ in macro values -> the truncation is latent.
# Next candidate: check-doc-api-comments.py's Pass 1 detached detection with
# a comment followed by a #define then a declaration (the SP284 rule).  Check
# whether a comment separated from a declaration by a BLANK line followed by
# a #define run is mishandled.
import io, os, re
ROOT = '/mnt/f/AEAD'
HDR = os.path.join(ROOT, 'include/aead')
DECL = re.compile(
    r'^[ \t]*(?:AEAD_API\s+)[A-Za-z_][A-Za-z0-9_ \t\*]*?\b([a-z_][a-z0-9_]*)\s*\([^;{]*\)\s*;',
    re.M)
# find declarations preceded by: blank line, then #define, then declaration
cases = []
for fn in sorted(os.listdir(HDR)):
    if not fn.endswith('.h'):
        continue
    text = io.open(os.path.join(HDR, fn), encoding='utf-8', errors='replace').read()
    lines = text.splitlines()
    for m in DECL.finditer(text):
        ln = text.count('\n', 0, m.start())
        if ln >= 2 and lines[ln - 1].strip() == '' and lines[ln - 2].strip().startswith('#'):
            cases.append((fn, ln + 1, lines[ln - 2].strip()[:50]))
print('=== declarations preceded by blank + #define: %d ===' % len(cases))
for fn, ln, s in cases[:10]:
    print('  %-22s %-5d %s' % (fn, ln, s))


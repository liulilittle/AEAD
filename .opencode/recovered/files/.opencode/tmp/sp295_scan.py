#!/usr/bin/env python3
# SP295: check-doc-enum-comments.py's split_members() is called PER LINE, so
# a multi-line comment inside an enum body loses its in_comment state.
# Check: does any enum body contain a multi-line comment?
import io, os, re
ROOT = '/mnt/f/AEAD'
HDR = os.path.join(ROOT, 'include/aead')
ENUM = re.compile(
    r'typedef\s+enum\s*([A-Za-z_][A-Za-z0-9_]*)?\s*\{([^}]*)\}\s*([A-Za-z_][A-Za-z0-9_]*)\s*;',
    re.S)
multi = []
for fn in sorted(os.listdir(HDR)):
    if not fn.endswith('.h'):
        continue
    text = io.open(os.path.join(HDR, fn), encoding='utf-8', errors='replace').read()
    for m in ENUM.finditer(text):
        body = m.group(2)
        # a /* that is not closed on the same line
        for i, line in enumerate(body.splitlines()):
            if '/*' in line and '*/' not in line:
                multi.append((fn, m.group(3), i, line.strip()[:60]))
print('=== enum lines with an unclosed /* (multi-line comment): %d ===' % len(multi))
for fn, st, i, s in multi[:15]:
    print('  %-22s %-28s %-4d %s' % (fn, st, i, s))


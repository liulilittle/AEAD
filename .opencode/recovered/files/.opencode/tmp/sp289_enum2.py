#!/usr/bin/env python3
# SP289: check-doc-enums.py's members_of splits on ',' AFTER strip_comments.
# A member value like "1 << 2" is fine.  But a member with a trailing comma
# inside a comment is stripped.  What about a member value containing a
# comma inside parentheses, e.g. "AEAD_X = (1, 2)"?  C doesn't allow that in
# an enum, so it's moot.
#
# Real check: does members_of handle a member whose value is a MACRO
# (e.g. "AEAD_X = AEAD_SOME_MACRO")?  resolve() rejects it as unparseable.
# Does the header have such members?
import io, os, re
ROOT = '/mnt/f/AEAD'
HDR = os.path.join(ROOT, 'include/aead')
def strip_comments(t):
    return re.sub(r'/\*.*?\*/', '', t, flags=re.S)
ENUM = re.compile(
    r'typedef\s+enum\s*([A-Za-z_][A-Za-z0-9_]*)?\s*\{([^}]*)\}\s*([A-Za-z_][A-Za-z0-9_]*)\s*;',
    re.S)
macros = []
for fn in sorted(os.listdir(HDR)):
    if not fn.endswith('.h'):
        continue
    text = strip_comments(io.open(os.path.join(HDR, fn), encoding='utf-8', errors='replace').read())
    for m in ENUM.finditer(text):
        for f in m.group(2).split(','):
            if '=' in f:
                v = f.split('=', 1)[1].strip()
                if not re.match(r'^\d+$', v):
                    macros.append((fn, m.group(3), f.strip()[:60]))
print('=== enum members with non-numeric values: %d ===' % len(macros))
for fn, st, s in macros[:15]:
    print('  %-22s %-28s %s' % (fn, st, s))


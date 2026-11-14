#!/usr/bin/env python3
# SP291: check-doc-structs.py's fields_of splits on ';' -- a field whose
# comment contains a ';' would be split (but strip_comments is applied
# first).  A field with an array size containing ';' is impossible in C.
# So the only remaining check: does fields_of handle a struct with a
# nested struct/union body?  The header has none (all opaque[] arrays).
import io, os, re
ROOT = '/mnt/f/AEAD'
HDR = os.path.join(ROOT, 'include/aead')
def strip_comments(t):
    return re.sub(r'/\*.*?\*/', '', t, flags=re.S)
HDR_STRUCT = re.compile(
    r'typedef\s+struct\s*([A-Za-z_][A-Za-z0-9_]*)?\s*\{([^}]*)\}\s*([A-Za-z_][A-Za-z0-9_]*)\s*;',
    re.S)
nested = []
for fn in sorted(os.listdir(HDR)):
    if not fn.endswith('.h'):
        continue
    text = strip_comments(io.open(os.path.join(HDR, fn), encoding='utf-8', errors='replace').read())
    for m in HDR_STRUCT.finditer(text):
        if '{' in m.group(2):
            nested.append((fn, m.group(3)))
print('=== structs with nested braces: %d ===' % len(nested))
for fn, st in nested[:10]:
    print('  %-22s %s' % (fn, st))


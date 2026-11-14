#!/usr/bin/env python3
# SP291: two fixes to apply:
#  (1) check-doc-macro-usage.py: all_text() must scan examples/ (D-608).
#  (2) check-doc-structs.py: HDR_STRUCT's [^}]* truncates a body containing a
#      '}' inside a comment.  Check the real tree.
import io, os, re
ROOT = '/mnt/f/AEAD'
HDR = os.path.join(ROOT, 'include/aead')
def strip_comments(t):
    return re.sub(r'/\*.*?\*/', '', t, flags=re.S)
HDR_STRUCT = re.compile(
    r'typedef\s+struct\s*([A-Za-z_][A-Za-z0-9_]*)?\s*\{([^}]*)\}\s*([A-Za-z_][A-Za-z0-9_]*)\s*;',
    re.S)
trunc = []
for fn in sorted(os.listdir(HDR)):
    if not fn.endswith('.h'):
        continue
    text = strip_comments(io.open(os.path.join(HDR, fn), encoding='utf-8', errors='replace').read())
    for m in HDR_STRUCT.finditer(text):
        start = m.end() - len(m.group(0)) + m.group(0).rfind('{')
        depth = 0
        i = start
        while i < len(text):
            if text[i] == '{':
                depth += 1
            elif text[i] == '}':
                depth -= 1
                if depth == 0:
                    break
            i += 1
        if m.group(2) != text[start + 1:i]:
            trunc.append((fn, m.group(3)))
print('=== struct bodies truncated: %d ===' % len(trunc))
for fn, st in trunc[:10]:
    print('  %-22s %s' % (fn, st))


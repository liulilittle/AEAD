#!/usr/bin/env python3
# SP289: check-doc-enums.py blind spots:
#  (1) ENUM's [^}]* truncates a body containing a '}' inside a comment;
#  (2) members_of splits on ',' -- a member with a comment containing a comma
#      is split wrongly (but strip_comments is applied first);
#  (3) members_of splits on ',' -- a member value like "1 << 2" is fine, but
#      a value containing a comma (e.g. "(1, 2)") would break;
#  (4) resolve() only accepts ^\d+$ -- a hex value "0x1" is rejected as
#      unparseable.
import io, os, re
ROOT = '/mnt/f/AEAD'
HDR = os.path.join(ROOT, 'include/aead')
DOCS = os.path.join(ROOT, 'docs')
def strip_comments(t):
    return re.sub(r'/\*.*?\*/', '', t, flags=re.S)
ENUM = re.compile(
    r'typedef\s+enum\s*([A-Za-z_][A-Za-z0-9_]*)?\s*\{([^}]*)\}\s*([A-Za-z_][A-Za-z0-9_]*)\s*;',
    re.S)
# (1) STRUCT-style truncation
trunc = []
for fn in sorted(os.listdir(HDR)):
    if not fn.endswith('.h'):
        continue
    text = strip_comments(io.open(os.path.join(HDR, fn), encoding='utf-8', errors='replace').read())
    for m in ENUM.finditer(text):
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
print('=== ENUM bodies truncated: %d ===' % len(trunc))
for fn, st in trunc[:10]:
    print('  %-22s %s' % (fn, st))

# (4) hex values in header enums
print()
hexes = []
for fn in sorted(os.listdir(HDR)):
    if not fn.endswith('.h'):
        continue
    text = strip_comments(io.open(os.path.join(HDR, fn), encoding='utf-8', errors='replace').read())
    for m in ENUM.finditer(text):
        for f in m.group(2).split(','):
            if '=' in f:
                v = f.split('=', 1)[1].strip()
                if v.startswith('0x') or v.startswith('0X'):
                    hexes.append((fn, m.group(3), v))
print('=== enum members with hex values: %d ===' % len(hexes))
for fn, st, v in hexes[:10]:
    print('  %-22s %-28s %s' % (fn, st, v))


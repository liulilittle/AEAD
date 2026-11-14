#!/usr/bin/env python3
# SP289: negative values! resolve() only accepts ^\d+$ -- a negative value
# like "-1" is rejected as unparseable.  Does the header have negative enum
# values, and does the gate handle them?
import io, os, re
ROOT = '/mnt/f/AEAD'
HDR = os.path.join(ROOT, 'include/aead')
def strip_comments(t):
    return re.sub(r'/\*.*?\*/', '', t, flags=re.S)
ENUM = re.compile(
    r'typedef\s+enum\s*([A-Za-z_][A-Za-z0-9_]*)?\s*\{([^}]*)\}\s*([A-Za-z_][A-Za-z0-9_]*)\s*;',
    re.S)
def resolve(members):
    out = {}
    nxt = 0
    for name, v in members.items():
        if v is None:
            out[name] = nxt
        else:
            m = re.match(r'^(\d+)$', v)
            if not m:
                return None
            out[name] = int(m.group(1))
        nxt = out[name] + 1
    return out
bad = []
for fn in sorted(os.listdir(HDR)):
    if not fn.endswith('.h'):
        continue
    text = strip_comments(io.open(os.path.join(HDR, fn), encoding='utf-8', errors='replace').read())
    for m in ENUM.finditer(text):
        body = m.group(2)
        members = {}
        for f in body.split(','):
            f = re.sub(r'\s+', ' ', f).strip()
            if not f:
                continue
            if '=' in f:
                n, v = f.split('=', 1)
                members[n.strip()] = v.strip()
            else:
                members[f] = None
        if resolve(members) is None:
            bad.append((fn, m.group(3)))
print('=== enums whose resolve() returns None: %d ===' % len(bad))
for fn, st in bad[:10]:
    print('  %-22s %s' % (fn, st))


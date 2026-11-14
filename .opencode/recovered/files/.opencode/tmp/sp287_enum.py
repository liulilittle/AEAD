#!/usr/bin/env python3
# SP287: does ENUM's [^}]* body stop at the first '}' inside the body?
# A comment containing '}' or a nested brace would truncate the body and
# make members invisible.
import io, os, re

ROOT = '/mnt/f/AEAD'
HDR = os.path.join(ROOT, 'include/aead')

ENUM = re.compile(
    r'typedef\s+enum\s*([A-Za-z_][A-Za-z0-9_]*)?\s*\{([^}]*)\}\s*([A-Za-z_][A-Za-z0-9_]*)\s*;',
    re.S)

issues = []
for fn in sorted(os.listdir(HDR)):
    if not fn.endswith('.h'):
        continue
    p = os.path.join(HDR, fn)
    text = io.open(p, encoding='utf-8', errors='replace').read()
    for m in ENUM.finditer(text):
        body = m.group(2)
        # Count '{' and '}' in the body: a '}' inside a comment would have
        # truncated the body, so the counts should balance to 0.
        opens = body.count('{')
        closes = body.count('}')
        if opens != closes:
            issues.append((fn, m.group(3), opens, closes, body[:60]))
        # Also: does the body contain '}' that is NOT the closing one?
        # The regex stops at the first '}', so a '}' in a comment means the
        # real closing brace is later and the body is truncated.

print('=== enum bodies with unbalanced braces: %d ===' % len(issues))
for fn, st, o, c, b in issues[:20]:
    print('  %-22s %-28s open=%d close=%d %s' % (fn, st, o, c, b))


#!/usr/bin/env python3
# SP287: check-doc-enum-comments.py's MEMBER regex runs on the enum BODY
# with re.M.  A member line whose comment contains a comma would be split
# by the MEMBER pattern's [^,]+? value group?  Check: does MEMBER handle
# trailing comments with commas?
import io, os, re

ROOT = '/mnt/f/AEAD'
HDR = os.path.join(ROOT, 'include/aead')

MEMBER = re.compile(
    r'^[ \t]*(?P<name>[A-Z][A-Z0-9_]*)\s*(?:=\s*(?P<value>[^,]+?))?\s*,?\s*(?:/\*\s*(?P<comment>.*?)\s*\*/)?\s*$',
    re.M)

# Find enum bodies and check each member line against MEMBER.
ENUM = re.compile(
    r'typedef\s+enum\s*([A-Za-z_][A-Za-z0-9_]*)?\s*\{([^}]*)\}\s*([A-Za-z_][A-Za-z0-9_]*)\s*;',
    re.S)

missed = []
for fn in sorted(os.listdir(HDR)):
    if not fn.endswith('.h'):
        continue
    p = os.path.join(HDR, fn)
    text = io.open(p, encoding='utf-8', errors='replace').read()
    for m in ENUM.finditer(text):
        body = m.group(2)
        matched = set()
        for mm in MEMBER.finditer(body):
            matched.add(body.count('\n', 0, mm.start()))
        for ln, line in enumerate(body.splitlines()):
            s = line.strip()
            if not s or s.startswith('/*') or s.startswith('*'):
                continue
            if ln not in matched:
                missed.append((fn, m.group(3), ln, s[:70]))

print('=== member lines NOT matched by MEMBER: %d ===' % len(missed))
for fn, st, ln, s in missed[:25]:
    print('  %-22s %-28s %-4d %s' % (fn, st, ln, s))


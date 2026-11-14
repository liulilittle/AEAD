#!/usr/bin/env python3
# SP287: the ENUM regex uses [^}]* -- a comment containing '}' inside the
# enum body would truncate it.  Check whether any enum body contains a
# comment with '}' (which would mean the regex stopped early and members
# after it were missed).
import io, os, re

ROOT = '/mnt/f/AEAD'
HDR = os.path.join(ROOT, 'include/aead')

# Find all typedef enum blocks with a brace-matching scan (not [^}]*).
for fn in sorted(os.listdir(HDR)):
    if not fn.endswith('.h'):
        continue
    p = os.path.join(HDR, fn)
    text = io.open(p, encoding='utf-8', errors='replace').read()
    for m in re.finditer(r'typedef\s+enum\s*([A-Za-z_][A-Za-z0-9_]*)?\s*\{', text):
        # brace-match from the '{'
        start = m.end() - 1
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
        body = text[start + 1:i]
        # Does the body contain a '}' inside a comment?
        if re.search(r'/\*[^}]*\}', body):
            print('%s :: %s :: comment with } inside body' % (fn, m.group(1)))
            print('  body head:', body[:80])


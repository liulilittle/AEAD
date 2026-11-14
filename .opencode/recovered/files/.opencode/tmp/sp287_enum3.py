#!/usr/bin/env python3
# SP287: check-doc-enum-comments.py uses [^}]* for the body.  If an enum
# body contains a '}' inside a COMMENT, the regex truncates the body and
# members after it are invisible.  Scan the real tree for enums whose
# brace-matched body differs from the [^}]* body.
import io, os, re

ROOT = '/mnt/f/AEAD'
HDR = os.path.join(ROOT, 'include/aead')

ENUM_NAIVE = re.compile(
    r'typedef\s+enum\s*([A-Za-z_][A-Za-z0-9_]*)?\s*\{([^}]*)\}\s*([A-Za-z_][A-Za-z0-9_]*)\s*;',
    re.S)

for fn in sorted(os.listdir(HDR)):
    if not fn.endswith('.h'):
        continue
    p = os.path.join(HDR, fn)
    text = io.open(p, encoding='utf-8', errors='replace').read()
    for m in ENUM_NAIVE.finditer(text):
        naive_body = m.group(2)
        # brace-match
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
        real_body = text[start + 1:i]
        if naive_body != real_body:
            print('%s :: %s :: naive=%d real=%d' % (
                fn, m.group(3), len(naive_body), len(real_body)))
            # show the first difference
            for k in range(min(len(naive_body), len(real_body))):
                if naive_body[k] != real_body[k]:
                    print('  first diff at %d: naive=%r real=%r' % (
                        k, naive_body[k:k + 20], real_body[k:k + 20]))
                    break


#!/usr/bin/env python3
# SP269: function-declaration comments -- is the comment attached to its
# declaration?  A comment block separated from the declaration by a blank
# line is detached (it documents nothing and drifts).
import io, os, re

ROOT = '/mnt/f/AEAD'
HDR = os.path.join(ROOT, 'include/aead')

# A block comment followed by lines, then a declaration.
# We look for: comment end line, then a GAP (blank line), then a declaration.
DECL = re.compile(
    r'^[ \t]*(?:AEAD_API\s+)?[A-Za-z_][A-Za-z0-9_ \t\*]*?\b([a-z_][a-z0-9_]*)\s*\([^;{]*\)\s*;',
    re.M)

detached = []
total = 0
for fn in sorted(os.listdir(HDR)):
    if not fn.endswith('.h'):
        continue
    lines = io.open(os.path.join(HDR, fn), encoding='utf-8',
                    errors='replace').read().splitlines()
    # Find comment blocks and the line they end on.
    i = 0
    while i < len(lines):
        s = lines[i].strip()
        if s.startswith('/*'):
            # Find the end of this comment.
            j = i
            while j < len(lines) and '*/' not in lines[j]:
                j += 1
            # The line after the comment must be the declaration (no blank gap).
            if j + 1 < len(lines):
                nxt = lines[j + 1].strip()
                if nxt == '':
                    # Blank line between comment and whatever follows: detached
                    # unless the comment is a section header (ends with '.' or
                    # is a one-line standalone note).
                    body = ' '.join(l.strip('/* ').strip() for l in lines[i:j + 1])
                    if not body.endswith('.') and len(body) > 40:
                        detached.append((fn, i + 1, body[:70]))
            i = j + 1
        else:
            i += 1
        total += 1

print('=== comment blocks scanned: %d ===' % total)
print('=== comment blocks separated from the next line by a blank line: %d ==='
      % len(detached))
for fn, ln, body in detached:
    print('  %-22s line %-5d %s' % (fn, ln, body))


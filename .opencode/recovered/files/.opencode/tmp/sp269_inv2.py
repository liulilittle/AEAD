#!/usr/bin/env python3
# SP269: a comment block that is IMMEDIATELY followed by a declaration but
# separated from it by a blank line is detached -- it looks like it documents
# the declaration, but the blank line breaks the attachment.
import io, os, re

ROOT = '/mnt/f/AEAD'
HDR = os.path.join(ROOT, 'include/aead')

DECL = re.compile(
    r'^[ \t]*(?:AEAD_API\s+)?[A-Za-z_][A-Za-z0-9_ \t\*]*?\b([a-z_][a-z0-9_]*)\s*\([^;{]*\)\s*;')

detached = []
total = 0
for fn in sorted(os.listdir(HDR)):
    if not fn.endswith('.h'):
        continue
    lines = io.open(os.path.join(HDR, fn), encoding='utf-8',
                    errors='replace').read().splitlines()
    i = 0
    while i < len(lines):
        s = lines[i].strip()
        if s.startswith('/*'):
            j = i
            while j < len(lines) and '*/' not in lines[j]:
                j += 1
            total += 1
            # Skip blank lines; if a declaration follows, the comment was
            # separated from it by a gap.
            k = j + 1
            gap = 0
            while k < len(lines) and lines[k].strip() == '':
                gap += 1
                k += 1
            if gap > 0 and k < len(lines) and DECL.match(lines[k]):
                body = ' '.join(l.strip('/* ').strip() for l in lines[i:j + 1])
                detached.append((fn, i + 1, gap, body[:60], lines[k].strip()[:50]))
            i = j + 1
        else:
            i += 1

print('=== comment blocks scanned: %d ===' % total)
print('=== comment blocks separated from a declaration by a blank line: %d ==='
      % len(detached))
for fn, ln, gap, body, decl in detached:
    print('  %-22s line %-5d gap=%d  %s' % (fn, ln, gap, body))
    print('      -> %s' % decl)


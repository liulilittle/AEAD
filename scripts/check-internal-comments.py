#!/usr/bin/env python3
# SP270/SP286: internal inline function comment coverage gate.
#
# An internal `static inline` function has no docs page -- its header comment
# is its only documentation.  A function is covered when a comment sits
# directly above it (a documented family) or when it is the immediate
# continuation of the preceding inline member (the family body rule of
# SP286: a blank line between members is legal).
import io, os, re, sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SRC = os.path.join(ROOT, 'src')

INLINE = re.compile(
    r'^[ \t]*(?:static\s+inline|AEAD_INLINE)\s+'
    r'[A-Za-z_][A-Za-z0-9_ \t\*]*?\b([a-z_][a-z0-9_]*)\s*\([^;{]*?\)\s*\{',
    re.M)

DIRECTIVE = re.compile(r'#\s*(?:if|ifdef|ifndef|else|elif|endif)\b')


def body_extent(lines, idx):
    """Last line index of the '{ ... }' block that starts at or after idx."""
    i = idx
    while i < len(lines) and '{' not in lines[i]:
        i += 1
    depth = 0
    while i < len(lines):
        depth += lines[i].count('{') - lines[i].count('}')
        if depth <= 0:
            return i
        i += 1
    return len(lines) - 1


uncovered = []
total = 0

for dirpath, dirnames, filenames in os.walk(SRC):
    dirnames[:] = [d for d in dirnames if d not in ('CMakeFiles', '.git')]
    for fn in sorted(filenames):
        if not fn.endswith(('.h', '.hpp', '.inc')):
            continue
        p = os.path.join(dirpath, fn)
        text = io.open(p, encoding='utf-8', errors='replace').read()
        lines = text.split('\n')
        start_line = {}
        for m in INLINE.finditer(text):
            ln = text.count('\n', 0, m.start())
            start_line[ln] = m.group(1)
        total += len(start_line)
        extents = {k: body_extent(lines, k) for k in start_line}
        covered = set()
        for idx in sorted(start_line):
            # (a) a comment directly above (allowing trailing blank/directive
            #     lines that belong to the comment block)
            j = idx - 1
            while j >= 0:
                s = lines[j].strip()
                if s == '' or DIRECTIVE.match(s):
                    j -= 1
                    continue
                break
            if j >= 0 and '*/' in lines[j]:
                covered.add(idx)
                continue
            # (b) immediate continuation of the preceding inline member's
            #     body (a blank line between members is legal, SP286).
            j = idx - 1
            while j >= 0 and lines[j].strip() == '':
                j -= 1
            if j >= 0 and any(a <= j <= b for a, b in extents.items() if a != idx):
                covered.add(idx)
        for idx, name in start_line.items():
            if idx not in covered:
                uncovered.append((os.path.relpath(p, ROOT), idx + 1, name))

print('=== internal inline functions in src/: %d ===' % total)
print('=== with no covering comment: %d ===' % len(uncovered))
for fn, ln, name in uncovered:
    print('  %-40s line %-5d %s' % (fn, ln, name))

if uncovered:
    print()
    print('RESULT: FAIL -- %d internal function(s) have no comment' % len(uncovered))
    sys.exit(1)
print()
if total == 0:
    print('RESULT: FAIL -- zero internal inline functions scanned; the scan is not working')
    sys.exit(1)
print('RESULT: PASS -- every internal inline function has a comment')

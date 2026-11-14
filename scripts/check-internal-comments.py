#!/usr/bin/env python3
# SP270: internal inline function comment coverage gate.
#
# An internal `static inline` function has no docs page -- its header comment
# is its only documentation.  A run of consecutive inline definitions sharing
# one comment is a documented family (legal).
#
# This is a REPORT with a FAIL only for functions with no comment anywhere
# near them (not in a family run).
import io, os, re, sys

ROOT = '/mnt/f/AEAD'
SRC = os.path.join(ROOT, 'src')

INLINE = re.compile(
    r'^[ \t]*(?:static\s+inline|AEAD_INLINE)\s+'
    r'[A-Za-z_][A-Za-z0-9_ \t\*]*?\b([a-z_][a-z0-9_]*)\s*\([^;{]*\)\s*\{',
    re.M)

uncovered = []
total = 0

for dirpath, dirnames, filenames in os.walk(SRC):
    dirnames[:] = [d for d in dirnames if d not in ('CMakeFiles', '.git')]
    for fn in sorted(filenames):
        if not fn.endswith(('.h', '.hpp', '.inc')):
            continue
        p = os.path.join(dirpath, fn)
        lines = io.open(p, encoding='utf-8', errors='replace').read().splitlines()
        covered = set()
        for idx, line in enumerate(lines):
            if not INLINE.match(line):
                continue
            total += 1
            j = idx - 1
            while j >= 0 and INLINE.match(lines[j]):
                j -= 1
            if j >= 0 and '*/' in lines[j]:
                for k in range(j + 1, idx + 1):
                    covered.add(k)
        for idx, line in enumerate(lines):
            if INLINE.match(line) and idx not in covered:
                uncovered.append((os.path.relpath(p, ROOT), idx + 1,
                                  INLINE.match(line).group(1)))

print('=== internal inline functions in src/: %d ===' % total)
print('=== with no covering comment: %d ===' % len(uncovered))
for fn, ln, name in uncovered:
    print('  %-40s line %-5d %s' % (fn, ln, name))

if uncovered:
    print()
    print('RESULT: FAIL -- %d internal function(s) have no comment' % len(uncovered))
    sys.exit(1)
print()
print('RESULT: PASS -- every internal inline function has a comment')

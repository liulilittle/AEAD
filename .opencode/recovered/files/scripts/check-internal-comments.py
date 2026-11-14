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

# The signature may span lines: the opening brace can be on the next line
# ("AEAD_INLINE void f(...)\n{") or the parameter list can wrap.  Scan the
    r'[A-Za-z_][A-Za-z0-9_ \t\*]*?\b([a-z_][a-z0-9_]*)\s*\([^;{]*\)\s*\{',
# ^ anchors to a line start, and [^\n] keeps the match from leaking into the
# next line's content.
INLINE = re.compile(
    r'^[ \t]*(?:static\s+inline|AEAD_INLINE)\s+'
    r'[A-Za-z_][A-Za-z0-9_ \t\*]*?\b([a-z_][a-z0-9_]*)\s*\([^;{]*?\)\s*\{',
for dirpath, dirnames, filenames in os.walk(SRC):
    dirnames[:] = [d for d in dirnames if d not in ('CMakeFiles', '.git')]
    for fn in sorted(filenames):
        if not fn.endswith(('.h', '.hpp', '.inc')):
            continue
for dirpath, dirnames, filenames in os.walk(SRC):
        lines = io.open(p, encoding='utf-8', errors='replace').read().splitlines()
    for fn in sorted(filenames):
        if not fn.endswith(('.h', '.hpp', '.inc')):
            if not INLINE.match(line):
        p = os.path.join(dirpath, fn)
        lines = io.open(p, encoding='utf-8', errors='replace').read().splitlines()
        lines = text.splitlines()
        # Map each line index to the INLINE match that STARTS there (if any).
            # CONDITIONAL-COMPILATION lines that sit between them (#if/#else/
            # arch-specific bodies), so a family split by #if still counts as
            # still counts as one documented run.  Other directives
            # (#define/#include/#pragma) are section boundaries and BREAK the
            # run -- skipping them would make a distant comment look like it
            # CONDITIONAL-COMPILATION lines that sit between them (#if/#else/
            # #endif around arch-specific bodies), so a family split by #if
            # still counts as one documented run.  Other directives
            # (#define/#include/#pragma) are section boundaries and BREAK the
        # walk-back can skip a whole function body instead of stopping at its
            # covers this function (the SP269 151-false-positive trap).
                m = re.match(r'#\s*(if|ifdef|ifndef|else|elif|endif)\b', s)
        # #endif around arch-specific bodies), so a family split by #if
        # still counts as one documented run.  Other directives
        # (#define/#include/#pragma) are section boundaries and BREAK the
        # run -- skipping them would make a distant comment look like it
                m = re.match(r'#\s*(if|ifdef|ifndef|else|elif|endif)\b', s)
print('=== internal inline functions in src/: %d ===' % total)
print('=== with no covering comment: %d ===' % len(uncovered))
        for idx, line in enumerate(lines):
            if INLINE.match(line) and idx not in covered:
                uncovered.append((os.path.relpath(p, ROOT), idx + 1,
            m = re.match(r'#\s*(if|ifdef|ifndef|else|elif|endif)\b', s)
                    covered.add(k)
    print('RESULT: FAIL -- %d internal function(s) have no comment' % len(uncovered))
print('=== with no covering comment: %d ===' % len(uncovered))
                uncovered.append((os.path.relpath(p, ROOT), idx + 1,
print('RESULT: PASS -- every internal inline function has a comment')
            for k in range(j + 1, idx + 1):
print('=== internal inline functions in src/: %d ===' % total)
print('=== with no covering comment: %d ===' % len(uncovered))
    print('RESULT: FAIL -- %d internal function(s) have no comment' % len(uncovered))
            uncovered.append((os.path.relpath(p, ROOT), idx + 1, name))
print()
print('RESULT: PASS -- every internal inline function has a comment')
print('=== with no covering comment: %d ===' % len(uncovered))
    print('RESULT: FAIL -- %d internal function(s) have no comment' % len(uncovered))
    print('  %-40s line %-5d %s' % (fn, ln, name))
print()
print('RESULT: PASS -- every internal inline function has a comment')
    print()
    print('RESULT: FAIL -- %d internal function(s) have no comment' % len(uncovered))
    sys.exit(1)
print()
print('RESULT: PASS -- every internal inline function has a comment')

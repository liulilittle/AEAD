#!/usr/bin/env python3
# SP286: scan src/ for directives between inline functions that the gate
# currently treats as section boundaries (breaks the family run) but that
# might be conditional-compilation-like or a multi-line inline body that
# swallows a function.
import io, os, re

ROOT = '/mnt/f/AEAD'
SRC = os.path.join(ROOT, 'src')
INLINE = re.compile(
    r'^[ \t]*(?:static\s+inline|AEAD_INLINE)\s+'
    r'[A-Za-z_][A-Za-z0-9_ \t\*]*?\b([a-z_][a-z0-9_]*)\s*\([^;{]*\)\s*\{',
    re.M)

COND = re.compile(r'#\s*(if|ifdef|ifndef|else|elif|endif)\b')

# Collect all directives and non-inline lines that appear between inline
# definitions, to see what shapes exist.
for dirpath, dirnames, filenames in os.walk(SRC):
    dirnames[:] = [d for d in dirnames if d not in ('CMakeFiles', '.git')]
    for fn in sorted(filenames):
        if not fn.endswith(('.h', '.hpp', '.inc')):
            continue
        p = os.path.join(dirpath, fn)
        lines = io.open(p, encoding='utf-8', errors='replace').read().splitlines()
        prev = -1
        for idx, line in enumerate(lines):
            if INLINE.match(line):
                if prev >= 0:
                    # between prev and idx
                    between = lines[prev:idx]
                    for k, b in enumerate(between):
                        s = b.strip()
                        if not s:
                            continue
                        if COND.match(s):
                            continue
                        if INLINE.match(b):
                            continue
                        print('%s:%d  between line %d and %d  %s' % (
                            os.path.relpath(p, ROOT), prev + 2 + k,
                            prev + 1, idx + 1, s[:70]))
                prev = idx


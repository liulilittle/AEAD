#!/usr/bin/env python3
# SP271: inventory the # lines that sit between inline functions and their
# family comment, to see which directive classes actually occur.
import io, os, re

ROOT = '/mnt/f/AEAD'
SRC = os.path.join(ROOT, 'src')
INC = os.path.join(ROOT, 'include/aead')

INLINE = re.compile(
    r'^[ \t]*(?:static\s+inline|AEAD_INLINE)\s+'
    r'[A-Za-z_][A-Za-z0-9_ \t\*]*?\b([a-z_][a-z0-9_]*)\s*\([^;{]*\)\s*\{',
    re.M)

DIRECTIVE = re.compile(r'^\s*#\s*(\w+)')

classes = {}
for base in (SRC, INC):
    for dirpath, dirnames, filenames in os.walk(base):
        dirnames[:] = [d for d in dirnames if d not in ('CMakeFiles', '.git')]
        for fn in sorted(filenames):
            if not fn.endswith(('.h', '.hpp', '.inc')):
                continue
            p = os.path.join(dirpath, fn)
            lines = io.open(p, encoding='utf-8', errors='replace').read().splitlines()
            for idx, line in enumerate(lines):
                if not INLINE.match(line):
                    continue
                # Walk back over preprocessor lines; record their directive.
                j = idx - 1
                while j >= 0:
                    m = DIRECTIVE.match(lines[j])
                    if m:
                        classes[m.group(1)] = classes.get(m.group(1), 0) + 1
                        j -= 1
                        continue
                    break

print('=== preprocessor directives found directly above inline functions ===')
for k, v in sorted(classes.items(), key=lambda x: -x[1]):
    print('  %-12s %d' % (k, v))


#!/usr/bin/env python3
# SP286: classify the missed inline definitions.
import io, os, re

ROOT = '/mnt/f/AEAD'
SRC = os.path.join(ROOT, 'src')
PREFIX = re.compile(r'^[ \t]*(?:static\s+inline|AEAD_INLINE)\b')
INLINE = re.compile(
    r'^[ \t]*(?:static\s+inline|AEAD_INLINE)\s+'
    r'[A-Za-z_][A-Za-z0-9_ \t\*]*?\b([a-z_][a-z0-9_]*)\s*\([^;{]*\)\s*\{',
    re.M)

shapes = {'brace-next-line': 0, 'sig-continues': 0, 'other': 0}
others = []
for dirpath, dirnames, filenames in os.walk(SRC):
    dirnames[:] = [d for d in dirnames if d not in ('CMakeFiles', '.git')]
    for fn in sorted(filenames):
        if not fn.endswith(('.h', '.hpp', '.inc')):
            continue
        p = os.path.join(dirpath, fn)
        lines = io.open(p, encoding='utf-8', errors='replace').read().splitlines()
        for i, line in enumerate(lines):
            if not PREFIX.match(line) or INLINE.match(line):
                continue
            # shape A: next non-empty line is '{'
            nxt = lines[i + 1].strip() if i + 1 < len(lines) else ''
            if nxt == '{':
                shapes['brace-next-line'] += 1
                continue
            # shape B: signature continues (contains '(' but no '{' yet)
            if '(' in line and '{' not in line:
                shapes['sig-continues'] += 1
                continue
            shapes['other'] += 1
            others.append((os.path.relpath(p, ROOT), i + 1, line.strip()[:80]))

print('=== shapes ===')
for k, v in shapes.items():
    print('  %-16s %d' % (k, v))
print()
print('=== other (first 10) ===')
for fn, ln, s in others[:10]:
    print('  %-42s line %-5d %s' % (fn, ln, s))


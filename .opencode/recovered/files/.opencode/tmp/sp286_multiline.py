#!/usr/bin/env python3
# SP286: could a multi-line inline definition (body spanning lines) be
# mis-detected by INLINE, causing a real inline function to be missed?
# INLINE requires the signature on ONE line ending with '{'.  A signature
# split across lines would NOT match -> function invisible to the gate.
import io, os, re

ROOT = '/mnt/f/AEAD'
SRC = os.path.join(ROOT, 'src')

# Any line starting with static inline / AEAD_INLINE (the gate's prefix),
# plus the next few lines, to spot multi-line signatures.
PREFIX = re.compile(r'^[ \t]*(?:static\s+inline|AEAD_INLINE)\b')
INLINE = re.compile(
    r'^[ \t]*(?:static\s+inline|AEAD_INLINE)\s+'
    r'[A-Za-z_][A-Za-z0-9_ \t\*]*?\b([a-z_][a-z0-9_]*)\s*\([^;{]*\)\s*\{',
    re.M)

missed = []
for dirpath, dirnames, filenames in os.walk(SRC):
    dirnames[:] = [d for d in dirnames if d not in ('CMakeFiles', '.git')]
    for fn in sorted(filenames):
        if not fn.endswith(('.h', '.hpp', '.inc')):
            continue
        p = os.path.join(dirpath, fn)
        lines = io.open(p, encoding='utf-8', errors='replace').read().splitlines()
        for i, line in enumerate(lines):
            if PREFIX.match(line) and not INLINE.match(line):
                missed.append((os.path.relpath(p, ROOT), i + 1, line.strip()[:90]))
                # show the following lines up to the opening brace
                for k in range(1, 6):
                    if i + k < len(lines):
                        missed.append((os.path.relpath(p, ROOT), i + 1 + k,
                                       '    > ' + lines[i + k].strip()[:90]))
                        if '{' in lines[i + k]:
                            break

print('=== static inline / AEAD_INLINE lines NOT matched by INLINE: %d ===' % len(missed))
for fn, ln, s in missed[:40]:
    print('  %-42s line %-5d %s' % (fn, ln, s))


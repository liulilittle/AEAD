#!/usr/bin/env python3
# SP294: the three macros are NOT in the unused list -- because they ARE used
# in .c files too (the .inc is included by a .c).  So the .inc omission is
# harmless today.  But check: is there a macro used ONLY in a .inc file?
import io, os, re
ROOT = '/mnt/f/AEAD'
INC = os.path.join(ROOT, 'include/aead')
names = set()
for f in sorted(os.listdir(INC)):
    if not f.endswith('.h'):
        continue
    txt = io.open(os.path.join(INC, f), encoding='utf-8', errors='replace').read()
    txt = re.sub(r'/\*.*?\*/', '', txt, flags=re.S)
    for m in re.finditer(r'#\s*define\s+([A-Za-z_][A-Za-z0-9_]*)', txt):
        names.add(m.group(1))
# collect all text the gate scans
SOURCE_DIRS = ['src', 'tests', 'bench', 'examples']
scanned = ''
for base in SOURCE_DIRS + ['docs', 'scripts']:
    for dirpath, dirnames, filenames in os.walk(os.path.join(ROOT, base)):
        dirnames[:] = [d for d in dirnames if d not in ('CMakeFiles', '.git', 'backups')]
        for fn in filenames:
            if fn.endswith(('.c', '.cpp', '.h', '.hpp', '.md', '.sh', '.py')):
                try:
                    scanned += io.open(os.path.join(dirpath, fn), encoding='utf-8', errors='replace').read()
                except Exception:
                    pass
# collect .inc text
inc_text = ''
for dirpath, dirnames, filenames in os.walk(os.path.join(ROOT, 'src')):
    for fn in sorted(filenames):
        if fn.endswith('.inc'):
            inc_text += io.open(os.path.join(dirpath, fn), encoding='utf-8', errors='replace').read()
only_inc = []
for n in sorted(names):
    in_inc = re.search(r'\b%s\b' % re.escape(n), inc_text)
    in_scanned = re.search(r'\b%s\b' % re.escape(n), scanned)
    if in_inc and not in_scanned:
        only_inc.append(n)
print('=== macros used ONLY in .inc files: %d ===' % len(only_inc))
for n in only_inc[:15]:
    print('  ' + n)


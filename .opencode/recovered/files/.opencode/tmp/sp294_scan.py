#!/usr/bin/env python3
# SP294: two candidate blind spots:
#  (1) check-doc-macro-usage.py's all_text() scans .c/.cpp/.h/.hpp/.md/.sh/.py
#      -- does it miss .inc files under src/?
#  (2) check-doc-commands.py's known_targets() -- does it cover all build trees?
import io, os, re
ROOT = '/mnt/f/AEAD'
# (1) .inc files under src/ and whether they reference public macros
inc_files = []
for dirpath, dirnames, filenames in os.walk(os.path.join(ROOT, 'src')):
    for fn in sorted(filenames):
        if fn.endswith('.inc'):
            inc_files.append(os.path.join(dirpath, fn))
print('=== .inc files under src/: %d ===' % len(inc_files))
# collect public macro names
INC = os.path.join(ROOT, 'include/aead')
names = set()
for f in sorted(os.listdir(INC)):
    if not f.endswith('.h'):
        continue
    txt = io.open(os.path.join(INC, f), encoding='utf-8', errors='replace').read()
    txt = re.sub(r'/\*.*?\*/', '', txt, flags=re.S)
    for m in re.finditer(r'#\s*define\s+([A-Za-z_][A-Za-z0-9_]*)', txt):
        names.add(m.group(1))
used = []
for p in inc_files:
    txt = io.open(p, encoding='utf-8', errors='replace').read()
    hits = sorted(n for n in names if re.search(r'\b%s\b' % re.escape(n), txt))
    if hits:
        used.append((os.path.relpath(p, ROOT), hits[:5]))
print('=== .inc files referencing public macros: %d ===' % len(used))
for rel, hits in used[:10]:
    print('  %-40s %s' % (rel, hits))


#!/usr/bin/env python3
# SP248: find every #define / typedef / enum value quoted in docs/api/*.md and
# verify the symbol actually exists in include/aead/.  A doc that quotes a
# nonexistent symbol is stale or typo'd (the aeada_chacha20_ctx class).
import os, re, io

ROOT = '/mnt/f/AEAD'
D = os.path.join(ROOT, 'docs/api')
INC = os.path.join(ROOT, 'include/aead')

# Collect every identifier defined in the public headers.
defined = set()
for f in os.listdir(INC):
    if not f.endswith('.h'):
        continue
    txt = io.open(os.path.join(INC, f), encoding='utf-8', errors='replace').read()
    for m in re.finditer(r'^\s*#\s*define\s+([A-Za-z_][A-Za-z0-9_]*)', txt, re.M):
        defined.add(m.group(1))
    for m in re.finditer(r'^\s*typedef\s+(?:struct|union|enum)?\s*([A-Za-z_][A-Za-z0-9_]*)', txt, re.M):
        defined.add(m.group(1))
    for m in re.finditer(r'^\s*(?:typedef\s+)?(enum|struct|union)\s+([A-Za-z_][A-Za-z0-9_]*)', txt, re.M):
        defined.add(m.group(2))

# Also collect typedef names from `} name;`
for f in os.listdir(INC):
    if not f.endswith('.h'):
        continue
    txt = io.open(os.path.join(INC, f), encoding='utf-8', errors='replace').read()
    for m in re.finditer(r'\}\s*([A-Za-z_][A-Za-z0-9_]*)\s*;', txt):
        defined.add(m.group(1))

print('defined symbols in include/aead: %d' % len(defined))

# Now scan docs for quoted symbols of the form AEAD_* / aead_* and check them.
missing = {}
for f in sorted(os.listdir(D)):
    if not f.endswith('.md'):
        continue
    txt = io.open(os.path.join(D, f), encoding='utf-8', errors='replace').read()
    for m in re.finditer(r'\b(AEAD_[A-Za-z0-9_]*|aead_[a-z0-9_]*)\b', txt):
        sym = m.group(1)
        if sym not in defined:
            missing.setdefault(sym, set()).add(f)

print()
print('=== quoted symbols NOT defined in include/aead ===')
if not missing:
    print('  (none)')
for sym, files in sorted(missing.items()):
    print('  %-42s in %d file(s): %s' % (sym, len(files), ', '.join(sorted(files)[:4])))
print()
print('total missing: %d' % len(missing))


#!/usr/bin/env python3
# SP248: collect EVERY public symbol from include/aead/*.h, catching indented
# #defines, enum members, typedefs, tags and AEAD_API prototypes.  Then flag
# doc-quoted symbols that do not exist anywhere under include/.
import os, re, io

ROOT = '/mnt/f/AEAD'
INC = os.path.join(ROOT, 'include/aead')

defined = set()
headers = set()
for f in sorted(os.listdir(INC)):
    if not f.endswith('.h'):
        continue
    headers.add(f[:-2])
    txt = io.open(os.path.join(INC, f), encoding='utf-8', errors='replace').read()
    txt = re.sub(r'/\*.*?\*/', '', txt, flags=re.S)
    txt = re.sub(r'//[^\n]*', '', txt)
    # any #define at any indentation
    for m in re.finditer(r'#\s*define\s+([A-Za-z_][A-Za-z0-9_]*)', txt):
        defined.add(m.group(1))
    # enum members: IDENT = value,   or  IDENT,
    for m in re.finditer(r'^\s*([A-Za-z_][A-Za-z0-9_]*)\s*(?:=\s*[^,\n]+)?\s*,?\s*$', txt, re.M):
        defined.add(m.group(1))
    # typedef names
    for m in re.finditer(r'\}\s*([A-Za-z_][A-Za-z0-9_]*)\s*;', txt):
        defined.add(m.group(1))
    for m in re.finditer(r'^\s*typedef\s+[^;]*?([A-Za-z_][A-Za-z0-9_]*)\s*;', txt, re.M):
        defined.add(m.group(1))
    # struct/union/enum tags
    for m in re.finditer(r'\b(?:struct|union|enum)\s+([A-Za-z_][A-Za-z0-9_]*)', txt):
        defined.add(m.group(1))
    # function prototypes: AEAD_API <ret> name(
    for m in re.finditer(r'\b(?:AEAD_API|extern)\b[^;{]*?\b([A-Za-z_][A-Za-z0-9_]*)\s*\(', txt):
        defined.add(m.group(1))

print('defined symbols: %d, header stems: %d' % (len(defined), len(headers)))

D = os.path.join(ROOT, 'docs/api')
missing = {}
for f in sorted(os.listdir(D)):
    if not f.endswith('.md'):
        continue
    txt = io.open(os.path.join(D, f), encoding='utf-8', errors='replace').read()
    txt = re.sub(r'/\*.*?\*/', '', txt, flags=re.S)
    for m in re.finditer(r'\b(AEAD_[A-Za-z0-9_]*|aead_[a-z0-9_]*)\b', txt):
        sym = m.group(1)
        if sym in defined or sym in headers:
            continue
        if sym.endswith('_'):
            continue
        missing.setdefault(sym, set()).add(f)

print()
print('=== quoted symbols NOT in include/aead ===')
for sym, files in sorted(missing.items()):
    print('  %-44s %s' % (sym, ', '.join(sorted(files)[:3])))
print()
print('total: %d' % len(missing))


#!/usr/bin/env python3
# SP248: collect EVERY public symbol declared in include/aead/*.h, including
# AEAD_API function prototypes.  Then flag doc-quoted symbols that do not exist.
import os, re, io

ROOT = '/mnt/f/AEAD'
INC = os.path.join(ROOT, 'include/aead')

defined = set()
for f in sorted(os.listdir(INC)):
    if not f.endswith('.h'):
        continue
    p = os.path.join(INC, f)
    txt = io.open(p, encoding='utf-8', errors='replace').read()
    # strip comments so commented-out decls don't count
    txt = re.sub(r'/\*.*?\*/', '', txt, flags=re.S)
    txt = re.sub(r'//[^\n]*', '', txt)
    for m in re.finditer(r'^\s*#\s*define\s+([A-Za-z_][A-Za-z0-9_]*)', txt, re.M):
        defined.add(m.group(1))
    for m in re.finditer(r'\}\s*([A-Za-z_][A-Za-z0-9_]*)\s*;', txt):
        defined.add(m.group(1))
    # function declarations: [AEAD_API] <ret> <name>(
    for m in re.finditer(r'^\s*(?:AEAD_API\s+|AEAD_API\s+AEAD_NONNULL\s+|extern\s+)'
                         r'(?:const\s+)?[A-Za-z_][A-Za-z0-9_]*\s*\**\s*'
                         r'([A-Za-z_][A-Za-z0-9_]*)\s*\(', txt, re.M):
        defined.add(m.group(1))
    # typedef ... name;  (non-brace form)
    for m in re.finditer(r'^\s*typedef\s+[^;]*?([A-Za-z_][A-Za-z0-9_]*)\s*;', txt, re.M):
        defined.add(m.group(1))

print('defined symbols in include/aead: %d' % len(defined))

D = os.path.join(ROOT, 'docs/api')
missing = {}
for f in sorted(os.listdir(D)):
    if not f.endswith('.md'):
        continue
    txt = io.open(os.path.join(D, f), encoding='utf-8', errors='replace').read()
    txt = re.sub(r'/\*.*?\*/', '', txt, flags=re.S)
    for m in re.finditer(r'\b(AEAD_[A-Za-z0-9_]*|aead_[a-z0-9_]*)\b', txt):
        sym = m.group(1)
        if sym not in defined:
            missing.setdefault(sym, set()).add(f)

print()
print('=== quoted symbols NOT declared in include/aead ===')
for sym, files in sorted(missing.items()):
    print('  %-44s %s' % (sym, ', '.join(sorted(files)[:3])))
print()
print('total missing: %d' % len(missing))


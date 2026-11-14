#!/usr/bin/env python3
# SP248: same as sp248_symbols2 but subtract header filenames (aead_xxx refers to
# aead_xxx.h) and typedef/struct names that live in headers we already read.
import os, re, io

ROOT = '/mnt/f/AEAD'
INC = os.path.join(ROOT, 'include/aead')

defined = set()
headers = set()
for f in sorted(os.listdir(INC)):
    if not f.endswith('.h'):
        continue
    headers.add(f[:-2])          # 'aead_kdf' from 'aead_kdf.h'
    txt = io.open(os.path.join(INC, f), encoding='utf-8', errors='replace').read()
    txt = re.sub(r'/\*.*?\*/', '', txt, flags=re.S)
    txt = re.sub(r'//[^\n]*', '', txt)
    for m in re.finditer(r'^\s*#\s*define\s+([A-Za-z_][A-Za-z0-9_]*)', txt, re.M):
        defined.add(m.group(1))
    for m in re.finditer(r'\}\s*([A-Za-z_][A-Za-z0-9_]*)\s*;', txt):
        defined.add(m.group(1))
    for m in re.finditer(r'^\s*(?:AEAD_API\s+|extern\s+)(?:const\s+)?[A-Za-z_][A-Za-z0-9_]*\s*\**\s*'
                         r'([A-Za-z_][A-Za-z0-9_]*)\s*\(', txt, re.M):
        defined.add(m.group(1))
    for m in re.finditer(r'^\s*typedef\s+[^;]*?([A-Za-z_][A-Za-z0-9_]*)\s*;', txt, re.M):
        defined.add(m.group(1))
    # struct/enum/union tags
    for m in re.finditer(r'^\s*(?:struct|union|enum)\s+([A-Za-z_][A-Za-z0-9_]*)', txt, re.M):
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
        # trailing underscore is often prose (aead_tls_handshake_)
        if sym.endswith('_'):
            continue
        missing.setdefault(sym, set()).add(f)

print()
print('=== quoted symbols NOT declared and NOT a header stem ===')
for sym, files in sorted(missing.items()):
    print('  %-44s %s' % (sym, ', '.join(sorted(files)[:3])))
print()
print('total: %d' % len(missing))


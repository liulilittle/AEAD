#!/usr/bin/env python3
# SP436d: verify parse_backend table covers all enum backends + alias consistency.
import io, os, re
ROOT = '/mnt/f/AEAD'

# enum
p = os.path.join(ROOT, 'include/aead/aead_common.h')
s = io.open(p, encoding='utf-8', errors='replace').read()
m = re.search(r'AEAD_BACKEND_AUTO\s*=\s*0\s*,(.*?)AEAD_BACKEND_COUNT', s, re.S)
enum_names = re.findall(r'AEAD_BACKEND_(\w+)', m.group(1)) if m else []
print('=== enum backends (non-AUTO/COUNT) ===')
for n in enum_names:
    print('  %s' % n)

# parse table
p2 = os.path.join(ROOT, 'src/core/aead_cpu.c')
s2 = io.open(p2, encoding='utf-8', errors='replace').read()
m2 = re.search(r'table\[\]\s*=\s*\{(.*?)\};', s2, re.S)
rows = re.findall(r'\{\s*"([^"]+)"\s*,\s*AEAD_BACKEND_(\w+)\s*\}', m2.group(1)) if m2 else []
print()
print('=== parse_backend table (%d rows) ===' % len(rows))
covered = set()
for name, b in rows:
    covered.add(b)
    print('  %-10s -> %s' % (name, b))

print()
missing = [n for n in enum_names if n not in covered]
print('enum backends not covered by parse table: %s' % (missing if missing else 'NONE'))
extra = [b for _, b in rows if b not in enum_names and b != 'AUTO']
print('parse targets not in enum: %s' % (extra if extra else 'NONE'))

# backend_name strings
p3 = os.path.join(ROOT, 'src/core/aead_core.c')
s3 = io.open(p3, encoding='utf-8', errors='replace').read()
m3 = re.search(r'aead_backend_name\s*\([^)]*\)\s*\{(.*?)\n\}', s3, re.S)
names = dict(re.findall(r'case\s+AEAD_BACKEND_(\w+):\s*return\s*"([^"]+)";', m3.group(1))) if m3 else {}
print()
print('=== backend_name strings ===')
for k, v in names.items():
    print('  %-10s -> "%s"' % (k, v))

# check every parse alias maps to a backend whose name is a prefix or alias
print()
print('=== alias -> name consistency ===')
for name, b in rows:
    nm = names.get(b, '?')
    ok = (name == nm) or (name in nm) or (nm in name) or name in ['c','aes','arm_ce','neon','ce','rvv','riscv','ppc','vsx','kvx','msa','lsx','lasx']
    print('  %-10s -> %-10s name="%s" %s' % (name, b, nm, 'OK' if ok else 'CHECK'))


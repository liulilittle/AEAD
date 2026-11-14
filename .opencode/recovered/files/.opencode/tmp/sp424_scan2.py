#!/usr/bin/env python3
# SP424b: verify parse table covers all 13 backends and matches backend_name.
import io, os, re
ROOT = '/mnt/f/AEAD'
p = os.path.join(ROOT, 'src/core/aead_cpu.c')
s = io.open(p, encoding='utf-8', errors='replace').read()

m = re.search(r'aead_parse_backend.*?table\[\] = \{(.*?)\};', s, re.S)
body = m.group(1)
entries = re.findall(r'\{\s*"([^"]+)"\s*,\s*(AEAD_BACKEND_\w+)\s*\}', body)
print('parse table entries: %d' % len(entries))
backends = {}
for name, be in entries:
    backends.setdefault(be, []).append(name)
for be in sorted(backends):
    print('  %-28s %s' % (be, backends[be]))

all_backends = ['AEAD_BACKEND_AUTO', 'AEAD_BACKEND_SOFT', 'AEAD_BACKEND_AESNI',
                'AEAD_BACKEND_AVX2', 'AEAD_BACKEND_VAES', 'AEAD_BACKEND_AVX512',
                'AEAD_BACKEND_GFNI', 'AEAD_BACKEND_NEON', 'AEAD_BACKEND_RISCV64',
                'AEAD_BACKEND_PPC64LE', 'AEAD_BACKEND_S390X', 'AEAD_BACKEND_MIPS64',
                'AEAD_BACKEND_LOONGARCH']
missing = [b for b in all_backends if b not in backends]
print('missing backends: %s' % (missing or 'none'))

# backend_name canonical strings
p2 = os.path.join(ROOT, 'src/core/aead_core.c')
s2 = io.open(p2, encoding='utf-8', errors='replace').read()
m2 = re.search(r'\baead_backend_name\s*\([^)]*\)\s*\{(.*?)\n\}', s2, re.S)
if m2:
    names = re.findall(r'return\s+"([^"]+)"', m2.group(1))
    print()
    print('backend_name canonical: %d' % len(names))
    print('  %s' % names)
    # check each canonical name is in parse table
    parse_names = set(n for n, _ in entries)
    missing_names = [n for n in names if n not in parse_names]
    print('canonical not in parse table: %s' % (missing_names or 'none'))


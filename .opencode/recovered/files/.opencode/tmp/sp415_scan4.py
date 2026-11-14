#!/usr/bin/env python3
# SP415d: fixed prefix comparison.
import io, os, re
ROOT = '/mnt/f/AEAD'
p = os.path.join(ROOT, 'src/core/aead_cpu.c')
s = io.open(p, encoding='utf-8', errors='replace').read()

m = re.search(r'static const aead_backend order\[\] = \{([^}]*)\}', s)
order = re.findall(r'(AEAD_BACKEND_\w+)', m.group(1))
print('order: %d entries' % len(order))

all_backends = ['AEAD_BACKEND_AUTO', 'AEAD_BACKEND_SOFT', 'AEAD_BACKEND_AESNI',
                'AEAD_BACKEND_AVX2', 'AEAD_BACKEND_VAES', 'AEAD_BACKEND_AVX512',
                'AEAD_BACKEND_GFNI', 'AEAD_BACKEND_NEON', 'AEAD_BACKEND_RISCV64',
                'AEAD_BACKEND_PPC64LE', 'AEAD_BACKEND_S390X', 'AEAD_BACKEND_MIPS64',
                'AEAD_BACKEND_LOONGARCH']
expected = [b for b in all_backends if b != 'AEAD_BACKEND_AUTO']

missing = [b for b in expected if b not in order]
extra = [b for b in order if b not in expected]
dup = [b for b in set(order) if order.count(b) > 1]
print('missing: %s' % (missing or 'none'))
print('extra: %s' % (extra or 'none'))
print('duplicates: %s' % (dup or 'none'))
print('SOFT is last: %s' % (order[-1] == 'AEAD_BACKEND_SOFT'))
ok = not missing and not extra and not dup and order[-1] == 'AEAD_BACKEND_SOFT'
print('all OK: %s' % ok)


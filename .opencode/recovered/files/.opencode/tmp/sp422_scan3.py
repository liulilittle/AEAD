#!/usr/bin/env python3
# SP422c: verify selftest_all order covers all 12 non-AUTO backends once.
import io, os, re
ROOT = '/mnt/f/AEAD'
p = os.path.join(ROOT, 'src/core/aead_init.c')
s = io.open(p, encoding='utf-8', errors='replace').read()

m = re.search(r'static const aead_backend order\[\] = \{([^}]*)\}', s)
order = re.findall(r'(AEAD_BACKEND_\w+)', m.group(1))
print('selftest_all order: %d' % len(order))
print('  %s' % order)

all_backends = ['AEAD_BACKEND_SOFT', 'AEAD_BACKEND_AESNI', 'AEAD_BACKEND_AVX2',
                'AEAD_BACKEND_VAES', 'AEAD_BACKEND_AVX512', 'AEAD_BACKEND_GFNI',
                'AEAD_BACKEND_NEON', 'AEAD_BACKEND_RISCV64', 'AEAD_BACKEND_PPC64LE',
                'AEAD_BACKEND_S390X', 'AEAD_BACKEND_MIPS64', 'AEAD_BACKEND_LOONGARCH']
missing = [b for b in all_backends if b not in order]
extra = [b for b in order if b not in all_backends]
dup = [b for b in set(order) if order.count(b) > 1]
print('missing: %s' % (missing or 'none'))
print('extra: %s' % (extra or 'none'))
print('duplicates: %s' % (dup or 'none'))
print('all OK: %s' % (not missing and not extra and not dup))

# guard check in selftest_all
print()
print('skip guard (compiled && available): %s' % ('aead_backend_compiled(b) || !aead_backend_available(b)' in s))
print('ran guard: %s' % ('ran != 0' in s))


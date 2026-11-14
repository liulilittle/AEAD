#!/usr/bin/env python3
# SP415c: verify pick_best order covers all 12 non-AUTO backends exactly once.
import io, os, re
ROOT = '/mnt/f/AEAD'
p = os.path.join(ROOT, 'src/core/aead_cpu.c')
s = io.open(p, encoding='utf-8', errors='replace').read()

m = re.search(r'static const aead_backend order\[\] = \{([^}]*)\}', s)
body = m.group(1)
order = re.findall(r'(AEAD_BACKEND_\w+)', body)
print('order: %d entries' % len(order))
print('  %s' % order)

# all 13 backends minus AUTO
all_backends = ['AUTO', 'SOFT', 'AESNI', 'AVX2', 'VAES', 'AVX512', 'GFNI',
                'NEON', 'RISCV64', 'PPC64LE', 'S390X', 'MIPS64', 'LOONGARCH']
expected = [b for b in all_backends if b != 'AUTO']
print('expected (non-AUTO): %d' % len(expected))

missing = [b for b in expected if b not in order]
extra = [b for b in order if b not in expected]
dup = [b for b in set(order) if order.count(b) > 1]
print('missing: %s' % (missing or 'none'))
print('extra: %s' % (extra or 'none'))
print('duplicates: %s' % (dup or 'none'))
print('SOFT is last: %s' % (order[-1] == 'SOFT'))
print('all OK: %s' % (not missing and not extra and not dup and order[-1] == 'SOFT'))


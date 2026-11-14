#!/usr/bin/env python3
# SP446b: verify selftest_all order vs pick_best + init state machine.
import io, os, re
ROOT = '/mnt/f/AEAD'

p = os.path.join(ROOT, 'src/core/aead_init.c')
s = io.open(p, encoding='utf-8', errors='replace').read()

# selftest_all order
m = re.search(r'static const aead_backend order\[\]\s*=\s*\{([^}]*)\}', s, re.S)
selftest_order = re.findall(r'AEAD_BACKEND_(\w+)', m.group(1)) if m else []
print('=== selftest_all order (%d) ===' % len(selftest_order))
for i, b in enumerate(selftest_order):
    print('%2d. %s' % (i, b))

# pick_best order
p2 = os.path.join(ROOT, 'src/core/aead_cpu.c')
s2 = io.open(p2, encoding='utf-8', errors='replace').read()
m2 = re.search(r'static const aead_backend order\[\]\s*=\s*\{([^}]*)\}', s2, re.S)
pick_order = re.findall(r'AEAD_BACKEND_(\w+)', m2.group(1)) if m2 else []
print()
print('=== pick_best order (%d) ===' % len(pick_order))
for i, b in enumerate(pick_order):
    print('%2d. %s' % (i, b))

# compare
print()
print('=== comparison ===')
print('selftest_all: %d backends' % len(selftest_order))
print('pick_best: %d backends' % len(pick_order))
print('selftest_all missing from pick_best: %s' % ([b for b in selftest_order if b not in pick_order] or 'NONE'))
print('pick_best missing from selftest_all: %s' % ([b for b in pick_order if b not in selftest_order] or 'NONE'))

# init state machine
print()
print('=== init state machine ===')
print('UNINIT -> CAS -> BUSY -> (cpu_init + selftest) -> OK/FAIL')
print('FAIL: returns ERR_INTERNAL immediately')
print('BUSY (other thread): spin until not BUSY, then OK/FAIL')
print('OK: returns AEAD_OK immediately')
print()
print('aead_init states: %s' % re.findall(r'AEAD_INIT_(\w+)', s))


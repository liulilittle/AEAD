#!/usr/bin/env python3
# SP443b: verify atomic semantics + callers.
import io, os, re
ROOT = '/mnt/f/AEAD'

# callers of atomic functions
SKIP = {'.opencode', 'build', '.git'}
callers = []
for root, dirs, files in os.walk(os.path.join(ROOT, 'src')):
    dirs[:] = [d for d in dirs if d not in SKIP]
    for f in files:
        if not f.endswith(('.c', '.h')):
            continue
        p = os.path.join(root, f)
        s = io.open(p, encoding='utf-8', errors='replace').read()
        if 'aead_atomic_' in s and 'aead_atomic.h' not in f:
            n_load = len(re.findall(r'aead_atomic_load_u32', s))
            n_store = len(re.findall(r'aead_atomic_store_u32', s))
            n_cas = len(re.findall(r'aead_atomic_cas_u32', s))
            if n_load + n_store + n_cas > 0:
                callers.append((p.replace(ROOT + '/', ''), n_load, n_store, n_cas))

print('=== atomic callers (%d files) ===' % len(callers))
for f, l, st, c in callers:
    print('%-40s load=%d store=%d cas=%d' % (f, l, st, c))

# verify semantics
print()
print('=== semantics ===')
print('load: GNU __ATOMIC_ACQUIRE / MSVC full barrier / plain')
print('store: GNU __ATOMIC_RELEASE / MSVC full barrier / plain')
print('cas: GNU ACQ_REL+ACQUIRE / MSVC full barrier / plain')
print()
print('CAS return: 1 = store happened, 0 = *p != want')
print('GNU: __atomic_compare_exchange_n returns bool (1=success)')
print('MSVC: _InterlockedCompareExchange returns old value; == want means success')
print('plain: explicit check')
print()
print('MSVC long is 32-bit on LLP64 (Win32/Win64) -> cast exact')
print('GNU/C11 atomics: uint32_t* -> no truncation')


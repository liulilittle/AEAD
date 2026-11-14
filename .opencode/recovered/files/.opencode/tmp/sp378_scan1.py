#!/usr/bin/env python3
# SP378: audit aead_key_expand.c fallback logic and contracts.
import io, os, re
ROOT = '/mnt/f/AEAD'
k = io.open(os.path.join(ROOT, 'src/core/aead_key_expand.c'), encoding='utf-8', errors='replace').read()
ih = io.open(os.path.join(ROOT, 'src/core/aead_internal.h'), encoding='utf-8', errors='replace').read()
sp4ih = io.open(os.path.join(ROOT, 'src/sp4/aead_sp4_internal.h'), encoding='utf-8', errors='replace').read()

# AES expand
aes = re.search(r'aead_aes_expand_key_auto\(.*?\)\s*\{(.*?)\n\}', k, re.S)
abody = aes.group(1)
print('=== aead_aes_expand_key_auto ===')
print('x86 switch on backend: %s' % ('switch (backend)' in abody))
print('GFNI gate (available): %s' % ('aead_backend_available(AEAD_BACKEND_GFNI)' in abody))
print('GFNI schedule call: %s' % ('aead_aes_expand_key_gfni' in abody))
print('portable fallback: %s' % ('aead_aes_expand_key(rk, key, key_len, rounds)' in abody))
# check all accelerated x86 backends included in switch
for be in ['AESNI', 'AVX2', 'VAES', 'AVX512', 'GFNI']:
    print('  case %s: %s' % (be, ('AEAD_BACKEND_%s' % be) in abody))

# SM4 expand
sm4 = re.search(r'aead_sm4_expand_key_auto\(.*?\)\s*\{(.*?)\n\}', k, re.S)
sbody = sm4.group(1)
print()
print('=== aead_sm4_expand_key_auto ===')
print('RISC-V ZKSED gate: %s' % ('AEAD_RV_ZKSED' in sbody))
print('riscv schedule call: %s' % ('aead_riscv_zkn_sm4_expand_key' in sbody))
print('portable fallback: %s' % ('aead_sm4_expand_key(rk, key)' in sbody))

# contract: byte-identical to portable (documented)
print()
print('=== contract ===')
print('SM4 byte-identical contract documented: %s' % ('byte-identical' in k))
print('differential test referenced: %s' % ('tests/sp4/test_sp4.c' in k))

# check the accelerated schedule functions exist
print()
print('=== accelerated schedule symbols ===')
for sym in ['aead_aes_expand_key_gfni', 'aead_riscv_zkn_sm4_expand_key']:
    found = False
    for root, dirs, files in os.walk(os.path.join(ROOT, 'src')):
        for f in files:
            if not f.endswith(('.c', '.h')):
                continue
            p = os.path.join(root, f)
            s = io.open(p, encoding='utf-8', errors='replace').read()
            if re.search(r'\b%s\s*\(' % sym, s) and not s.startswith('/*'):
                # check it's a definition (not just a call)
                if re.search(r'^[a-zA-Z].*\b%s\s*\([^;]*\)\s*\{' % sym, s, re.M):
                    found = True
                    print('  %-36s defined in %s' % (sym, p.replace(ROOT + '/', '')))
                    break
        if found:
            break
    if not found:
        print('  %-36s NOT FOUND as definition' % sym)

# AEAD_RV_ZKSED definition
zk = re.search(r'AEAD_RV_ZKSED\s+(0x[0-9A-Fa-f]+|\d+)', sp4ih)
print()
print('AEAD_RV_ZKSED = %s' % (zk.group(1) if zk else '?'))


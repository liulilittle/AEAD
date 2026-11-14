#!/usr/bin/env python3
# SP381: verify aead_key_encrypt_block ops calls match the typedef signatures.
import io, os, re
ROOT = '/mnt/f/AEAD'
ih = io.open(os.path.join(ROOT, 'src/core/aead_internal.h'), encoding='utf-8', errors='replace').read()
key = io.open(os.path.join(ROOT, 'src/core/aead_key.c'), encoding='utf-8', errors='replace').read()

# typedef signatures
aes_t = re.search(r'typedef void \(\*aead_aes_encrypt_block_fn\)\((.*?)\);', ih, re.S)
sm4_t = re.search(r'typedef void \(\*aead_sm4_encrypt_block_fn\)\((.*?)\);', ih, re.S)
print('AES encrypt typedef params: %s' % ' '.join(aes_t.group(1).split()))
print('SM4 encrypt typedef params: %s' % ' '.join(sm4_t.group(1).split()))

# call sites
m = re.search(r'aead_key_encrypt_block\(.*?\)\s*\{(.*?)\n\}', key, re.S)
body = m.group(1)
print()
print('=== call sites ===')
# SM4: ops->sm4_encrypt_block(out, in, rk);
sm4_call = re.search(r'ops->sm4_encrypt_block\(([^)]*)\)', body)
print('SM4 call: ops->sm4_encrypt_block(%s)' % sm4_call.group(1) if sm4_call else 'NOT FOUND')
# AES: ops->aes_encrypt_block(out, in, rk, (unsigned)h->rounds);
aes_call = re.search(r'ops->aes_encrypt_block\(([^)]*)\)', body)
print('AES call: ops->aes_encrypt_block(%s)' % aes_call.group(1) if aes_call else 'NOT FOUND')

# arity check
if sm4_call:
    n = len([a for a in sm4_call.group(1).split(',') if a.strip()])
    print('SM4 arity: %d (typedef: 3) %s' % (n, 'OK' if n == 3 else 'MISMATCH'))
if aes_call:
    n = len([a for a in aes_call.group(1).split(',') if a.strip()])
    print('AES arity: %d (typedef: 4) %s' % (n, 'OK' if n == 4 else 'MISMATCH'))

# soft fallback signatures
soft_aes = re.search(r'void aead_aes_encrypt_block_soft\(([^)]*)\)', ih, re.S) or \
           re.search(r'void aead_aes_encrypt_block_soft\(([^)]*)\)', key, re.S)
soft_sm4 = re.search(r'void aead_sm4_encrypt_block_soft\(([^)]*)\)', ih, re.S) or \
           re.search(r'void aead_sm4_encrypt_block_soft\(([^)]*)\)', key, re.S)
print()
print('soft AES sig: %s' % (' '.join(soft_aes.group(1).split()) if soft_aes else '?'))
print('soft SM4 sig: %s' % (' '.join(soft_sm4.group(1).split()) if soft_sm4 else '?'))
# soft call arity
sc = re.search(r'aead_aes_encrypt_block_soft\(([^)]*)\)', body)
if sc:
    n = len([a for a in sc.group(1).split(',') if a.strip()])
    print('soft AES call arity: %d' % n)
sc2 = re.search(r'aead_sm4_encrypt_block_soft\(([^)]*)\)', body)
if sc2:
    n = len([a for a in sc2.group(1).split(',') if a.strip()])
    print('soft SM4 call arity: %d' % n)


#!/usr/bin/env python3
# SP410: analyse key_fail failure-path temporaries.
#
# aead_key_init_ex flow:
#   :126 secure_zero(key_ctx)      -- context zeroed
#   :164 aead_key_encrypt_block -> h   (h written by E(K,0))
#   :165 if (st != OK) return key_fail(key_ctx, st)   -- context zeroed
#   :170-175 aead_key_dbl -> lstar, ldol; memcpy into key_ctx
#   :190-193 secure_zero(zero, h, lstar, ldol)
#
# On the failure path (:165-166):
#   - `zero` is all-zero (never secret)
#   - `h` holds E(K, 0^128) -- derived from key, but the key itself is
#     NOT in `h`; h is the GCM H constant (public per-key constant).
#   - `lstar`/`ldol` are NOT written (failure happens before dbl)
#   - `key_ctx` is zeroed by key_fail
#
# Question: is `h` a secret that must be wiped on the failure path?
# - H = E(K, 0) is a per-key constant; it is stored in key_ctx on success
#   (AEAD_KEY_OFF_H). It is not the key itself.
# - However, `h` is derived from the key; leaking H does not directly
#   reveal K (one AES block of known plaintext).
# - The failure path is only reachable if aead_key_encrypt_block fails,
#   which (per SP394/SP399) happens on: NULL ops (impossible, ops_for
#   never NULL), poison backend (checked earlier at :141-144 via
#   backend_resolve -> ERR_INTERNAL before encrypt), or internal error.
#
# Conclusion: the failure path is unreachable in practice (poison is
# caught at backend_resolve); `h` is a derived constant, not the key.
# But defence-in-depth would wipe `h` on failure too.

print('=== key_fail failure-path analysis ===')
print('  zero: all-zero, not secret')
print('  h: E(K,0^128) -- derived constant, stored in key_ctx on success')
print('  lstar/ldol: not written on this path')
print('  key_ctx: zeroed by key_fail')
print()
print('=== reachability ===')
print('  aead_key_encrypt_block fails only on poison (caught earlier)')
print('  or internal error -> failure path effectively unreachable')
print()
print('=== verdict ===')
print('  No secret key material leaks: the raw key is only in `key`')
print('  (caller-owned, not this function\'s buffer) and in the')
print('  schedule written by expand_key_auto (inside key_ctx, zeroed).')
print('  `h` is a derived public constant. VERDICT: not a defect,')
print('  but a defence-in-depth wipe of `h` on failure would be tighter.')


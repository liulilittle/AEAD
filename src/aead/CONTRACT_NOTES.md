# Phase 4 AEAD -- contract notes

`include/aead/*.h` is frozen and was **not** modified. Everything below is a
place where the implementation had to choose an interpretation, or where a
comment in the header disagrees with the header's own macros. Each item says
what the header says, what the code does, and why.

---

## 1. OCB key slots at offsets 272/288 are one doubling ahead of RFC 7253

**Header** (`aead_common.h:301-302`, layout table):

```
256  16  GCM / SM4-GCM hash subkey H = E(K, 0^128)
272  16  OCB L_* = dbl(E(K, 0^128))
288  16  OCB L_$ = dbl(L_*)
```

**Problem.** RFC 7253 section 4 defines `L_* = E(K, 0^128)` and
`L_$ = double(L_*)`. The header's `L_*` is the RFC's `L_$`, and the header's
`L_$` is the RFC's `L_0`. Reading those slots as the RFC's names shifts every
Offset by one doubling and produces a ciphertext that matches no vector.

**Implemented.** `src/aead/aead_ocb.c` derives all three constants itself from
`H` (which the header defines unambiguously):

```c
memset(s->L_star, 0, 16u);
aead_cipher_encrypt_block(&ref, s->L_star, s->L_star);  /* L_* = E(K, 0) */
aead_dbl_128(s->L_dollar, s->L_star);                   /* L_$ = dbl(L_*) */
aead_dbl_128(s->L_zero, s->L_dollar);                   /* L_0 = dbl(L_$) */
```

The two key slots are still filled by `aead_key_init` (Phase 3) and are simply
not read here. RFC 7253 Appendix A tuples 1-17 all pass, which is the proof
that the RFC's names are the ones in force.

**Action for Phase 3 (owner of `aead_key.c`)**: the header comment is what
should change (to `L_$ = dbl(E(K,0))` and `L_0 = dbl(L_$)`) if the slots are to
be consumed by anyone. This file does not depend on that decision.

---

## 2. SIV's 11-argument form can carry only one AD component

**Header** (`aead_aead.h:343-366`): `aead_siv_seal()` has one contiguous `aad`
plus a `nonce`, while `aead_siv_seal_ad()` takes the full component vector.

**Implemented.** `aead_siv_seal()` passes `(aad)` as component 1 and `(nonce)`
as the additional component, with the plaintext always last, which is exactly
RFC 5297 section 2.6. When `aad_len == 0` the AAD component is omitted entirely
rather than passed as an empty string; the two differ in S2V (an empty
component still goes through `dbl`/`xor`), and RFC 5297 A.1 has no AAD
component at all.

**Consequence, verified by test.** `aead_siv_seal()` with a nonce gives the
same tag as `aead_siv_seal_ad()` with components `(aad, nonce)`
(`test_aead_siv.c`, `aead_siv_deterministic`). RFC 5297 A.2 has **two** AD
components plus a nonce, i.e. three components, so the full vector is only
reachable through the internal `aead_siv_seal_extra()` (declared in
`src/aead/aead_modes_internal.h`, not public). The public 11-argument form
cannot express it, which is a limitation of the frozen signature, not of the
implementation.

---

## 3. GCM-SIV's `aead_siv_key` carries two schedules but only one is used

**Header** (`aead_aead.h:129-131`): "For AES-GCM-SIV pass cipher =
AEAD_CIPHER_AES_128 and key_len = 32".

**Implemented.** RFC 8452's key-generating key is 16 or 32 bytes; the
two-key context's `key_len` is twice that, and the first schedule
(`AEAD_SIV_OFF_SCHED1`) holds the key-generating key. The second schedule is
unused. `src/aead/aead_gcm_siv.c:gs_kgk()` therefore reads schedule 1 and
rejects AES-192 (RFC 8452 defines only AES-128 and AES-256 GCM-SIV) with
`AEAD_ERR_NOT_SUPPORTED`.

---

## 4. OCB tag truncation is not a plain prefix of the 16-byte tag

**Header** (`aead_aead.h:44-50`): OCB admits tags 8..16.

**Reality** (RFC 7253 section 5): "the ciphertext core and all of the bits of
the tag do depend on the tag length", because TAGLEN is encoded in the
nonce-derived `Offset_0`. So an 8-byte-tag ciphertext differs from a 16-byte
one, and the tag is not a truncation of the 16-byte tag. The test states this
explicitly (`test_aead_ocb.c`, `aead_ocb_tag_lengths`) so nobody "fixes" it
into a prefix. The 96-bit KAT (RFC 7253 Appendix A, last tuple) is the vector
that pins the encoding.

---

## 5. `aead_any_stream_*` retags the context between calls

**Header** (`aead_aead.h:489-533`): the any-stream context is a 576-byte union
and `aead_any_stream_mode()` returns "the mode latched at init".

**Implemented.** `src/aead/aead_policy.c` initialises the per-mode context in
place, then rewrites the 16-byte header's `kind` to
`AEAD_CTX_KIND_ANY_STREAM` and stores the mode in the header's unused
`reserved` word. Each subsequent call retags back to the per-mode kind, calls
the per-mode function, and restores the ANY tag. That keeps
`aead_any_stream_mode()` working, keeps every per-mode function's
`aead_hdr_valid()` check meaningful, and survives a `memcpy` of the context
(invariant I2). SIV and GCM-SIV have no streaming form and return
`AEAD_ERR_NOT_SUPPORTED`, which is the honest answer for a tag that depends on
the whole plaintext.

---

## 6. `aead_seal()`/`aead_open()` flatten AD components for non-SIV modes

**Header** (`aead_aead.h:157-162`): `ad` is "ordered AD components. For every
mode except SIV the components are concatenated in order."

**Implemented.** `src/aead/aead_policy.c:flatten_ad()` concatenates into a
1024-byte stack buffer and returns `AEAD_ERR_LENGTH_LIMIT` beyond that. The
alternative would be an allocation, which invariant I1 forbids; a bounded stack
buffer with a documented limit is the allocation-free equivalent. SIV passes
the vector through untouched, because RFC 5297 distinguishes the components.

---

## 7. EAX authenticates the ciphertext, not the plaintext

Not a header conflict, but the single most common EAX mistake, so it is
recorded: RFC 7253's sibling paper (Bellare-Rogaway-Wagner) defines
`OMAC^2` over **C**, not **P**. The Bellare-Rogaway-Wagner Appendix G vectors
only match with the ciphertext convention. `src/aead/aead_eax.c` documents this
at the update loop, and the nine KAT vectors pin it.

---

## 8. ChaCha20-Poly1305's length block counts octets, little-endian

Not a header conflict; recorded because the task brief said "little-endian 64
bit" and it is easy to carry GCM's *bit* count across by habit. RFC 8439
section 2.8 encodes the **octet** counts (the RFC's own AEAD-Construction dump
shows `0c00...` = 12 and `7200...` = 114 for a 12-byte AAD and a 114-byte
ciphertext). `src/aead/aead_ccp.c:ccp_tag()` uses `aead_store_le64()` on the
octet counts, and `test_aead_ccp.c:aead_ccp_little_endian_length_block`
recomputes the tag with a one-shot Poly1305 to prove it.

By contrast AES-GCM-SIV's length block (RFC 8452 section 4) is a little-endian
**bit** count: the section 8 worked example prints `3800000000000000` for a
7-byte AAD, i.e. 56 bits. `test_aead_gcm_siv.c` reproduces that worked example
step by step, so a byte-count encoding fails at the first differing
intermediate.

---

## 9. `aead_key_init` was not written here

`src/core/aead_key.c` belongs to Phase 3. The AEAD tests build their own
`aead_key`/`aead_siv_key` with `tests/aead/test_key_fixture.h`, which calls the
portable kernels directly (`aead_aes_expand_key`, `aead_aes_encrypt_block_soft`,
`aead_cmac_fill_key`, `aead_sm4_*`). The fixture is test-only, is not installed
and is not reachable from `src/`.

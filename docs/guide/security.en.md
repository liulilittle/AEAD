# Security model

English | [简体中文](security.zh.md)

---

## What this library does not do

Stating the boundaries matters more than listing features.

| Not done here | Why | Who should do it |
| --- | --- | --- |
| weak-key detection | needs a weak-key table, and "weak" depends on algorithm and use | caller / upper-layer protocol |
| nonce-reuse detection | the library is **stateless** and cannot remember used nonces | caller |
| per-key usage tracking (OCB's 2^48-block budget) | same | caller |
| providing randomness | a crypto library should not guess where entropy comes from | caller (system CSPRNG) |
| providing a hybrid combiner (ECDH + ML-KEM) | the combiner's correctness depends on protocol context | caller |
| zeroising the caller's plaintext buffer | the buffer belongs to the caller | caller |
| preventing the caller from consuming tentative streaming-decrypt output | impossible to prevent | caller (or use the one-shot API) |

**These are not defects, they are design.** A library that claims to "detect nonce
reuse for you" either needs global state (breaking thread safety and
determinism) or is lying.

---

## Constant-time guarantees

### Constant-time operations

| Operation | Guarantee |
| --- | --- |
| `aead_ct_memcmp` | running time depends only on `len` |
| `aead_secure_zero` | volatile stores, cannot be elided by the optimiser |
| AEAD tag verification | constant-time comparison |
| AES (all paths) | **the portable path has no tables** (M73 constraint); every backend is constant time |
| ChaCha20 / Poly1305 | constant time |
| PKCS#7 padding validation | constant time with respect to the padding contents |
| XTS key-equality check | constant time |
| ML-KEM decaps | constant time (implicit rejection) |
| ML-DSA verify | constant time (no secret) |

### How these claims are checked

The two claims a test can reach -- `aead_ct_memcmp` and `aead_pkcs7_unpad` -- are MEASURED, not
asserted. `tests/modes/test_constant_time.c` times two input classes alternately and compares them
with Welch's t-test (dudect method); `|t| < 4.5` means the distributions are indistinguishable. The
file carries a negative control -- an early-exit comparison that MUST be flagged -- because a
"no leak detected" result from a broken harness looks exactly like a passing test.

Scope, stated plainly: this detects **branch-dependent** leaks, which is what the source-level
claims above are about. It is **not** evidence against cross-core cache-timing attacks, which need
the victim's cache line evicted between measurements and cannot be provoked reliably inside one
process. A statistical test can also only fail to detect a leak, never prove one absent.

### Non-constant-time operations

| Operation | Reason | Impact |
| --- | --- | --- |
| **SM4 portable path** | table-lookup S-box | cache-timing observable |
| **SM4 AES-NI/AVX2/VAES/AVX-512 paths** | also table-driven | same |
| **SM4 GFNI path** | `vgf2p8affineqb` does the S-box in registers | **constant time** |
| **SM4 AArch64 SM4E path** | hardware instruction | **constant time** |
| **ML-DSA signing** | rejection-sampling loop depends on secret values | local timing observable |
| digest functions | input length affects running time (normal) | length is not a secret |

### Constant-time requirement for SM4

```c
/* check which backend is actually in use */
aead_key k;
aead_key_init(&k, AEAD_CIPHER_SM4, key_bytes, 16);

aead_backend b = aead_key_backend(&k);
if (b != AEAD_BACKEND_GFNI && b != AEAD_BACKEND_NEON) {
    /* the current path is not constant time */
}

/* force a constant-time backend (error if unavailable, no silent fallback) */
if (aead_backend_force(AEAD_BACKEND_GFNI) != AEAD_OK) {
    /* this CPU has no GFNI: either accept non-constant time or do not use SM4 */
}
```

**AES does not have this problem**: the portable path has no tables, so every
backend is constant time.

---

## Zeroisation of sensitive data

### Automatic

| Object | When it is wiped |
| --- | --- |
| `aead::key` (C++) | at destruction (`clear()` plus a volatile loop) |
| `aead::siv_key` | same |
| `aead::hash` / `shake` / `mac` / `kdf` | same |
| `aead::aead_stream` | same |
| streaming contexts | same |
| the `out` buffer of a failed one-shot decrypt | the whole `out_cap` is zeroised when `AEAD_ERR_AUTH_FAILED` is returned |
| HKDF's PRK (`aead_hkdf_sha256`) | zeroised inside the function |

### Your responsibility

| Object | Note |
| --- | --- |
| C `aead_key` | must call `aead_key_clear()` explicitly |
| C `aead_siv_key` | must call `aead_siv_key_clear()` explicitly |
| all C streaming contexts | must call `*_clear()` explicitly |
| plaintext buffers | the library does not wipe them (they are yours) |
| ML-KEM / ML-DSA secret keys | the library does not wipe them (no context object) |
| ML-KEM shared secret | the library does not wipe it |
| the key of `aead_poly1305` | the library does not wipe it |

```c
aead_secure_zero(sk, sizeof(sk));       /* ML-KEM / ML-DSA secret key */
aead_secure_zero(ss, sizeof(ss));       /* ML-KEM shared secret */
aead_secure_zero(plaintext, pt_len);    /* plaintext */
aead_key_clear(&key);                   /* C key context */
```

### What `aead_secure_zero` guarantees

```c
void aead_secure_zero(void *ptr, size_t len);
```

It uses **volatile stores** the optimiser cannot elide. That is why you cannot just
use `memset`: for a buffer that is never read again, the optimiser deletes the
`memset`.

`NULL` + `0` is a no-op.

---

## Failure semantics

### One-shot decrypt failure

```c
st = aead_gcm_open(&key, nonce, 12, NULL, 0, ct, ct_len, out, out_cap, tag, 16);
```

| Error | `out` state |
| --- | --- |
| `AEAD_ERR_AUTH_FAILED` | **the whole `out[0..out_cap)` is zeroised** |
| any other error | **`out` was never touched** (all validation happens before the first write) |

**Why zeroise `out_cap` rather than `in_len`**: the same buffer may hold stale
plaintext from a previous operation that an observer could recover.

### Streaming decrypt failure

```c
s.update(ct, n, out, out_cap, &produced);   /* out holds tentative plaintext */
st = s.final_decrypt(out, out_cap, &produced, tag, 16);
if (st != AEAD_OK) {
    /* you must discard every byte produced by earlier update calls */
    aead_secure_zero(recovered, recovered_len);
}
```

Streaming decryption **cannot** zeroise what it already emitted. `final_decrypt`
zeroises only the trailing bytes written by **that** call.

### The two-pass safe-decrypt recipe

When plaintext must never be observable on failure:

```c
/* Pass 1: verify the tag only */
aead_aead_params p = { 0 };
p.mode = AEAD_MODE_GCM;
p.key = &key;
p.nonce = nonce;
p.nonce_len = 12;
p.in = ct;
p.in_len = ct_len;
p.tag = tag;
p.tag_len = 16;
p.flags = AEAD_FLAG_VERIFY_ONLY;    /* out = NULL, out_cap = 0 */

st = aead_open(&p);
if (st != AEAD_OK) {
    return;    /* plaintext was never written */
}

/* Pass 2: the tag is confirmed, decrypt safely */
p.flags = AEAD_FLAG_NONE;
p.out = plaintext;
p.out_cap = pt_cap;
st = aead_open(&p);
```

Compilable example: `docs/snippets/snippet_security.c`.

**Cost**: two passes (about 2x time under GCM). **Benefit**: plaintext never
appears when authentication fails.

### Error codes are not subdivided

| Situation | Error code |
| --- | --- |
| AEAD tag mismatch | `AEAD_ERR_AUTH_FAILED` |
| tampered AAD | `AEAD_ERR_AUTH_FAILED` |
| tampered ciphertext | `AEAD_ERR_AUTH_FAILED` |
| PKCS#7 padding error | `AEAD_ERR_AUTH_FAILED` |
| HMAC mismatch | `AEAD_ERR_AUTH_FAILED` |
| Poly1305 mismatch | `AEAD_ERR_AUTH_FAILED` |
| invalid ML-DSA signature | `AEAD_ERR_AUTH_FAILED` |

**This is deliberate.** Subdividing would create a side channel. In particular,
a PKCS#7 padding error returns the same code as a MAC failure precisely to avoid a
padding oracle.

---

## Authentication semantics per mode

| Mode | Confidentiality | Authenticity | Deterministic | Notes |
| --- | --- | --- | --- | --- |
| GCM | yes | yes | no | a nonce must **never** be reused |
| CCM | yes | yes | no | lengths must be supplied up front |
| EAX | yes | yes | no | |
| OCB | yes | yes | no | 2^48-block per-key budget (caller's responsibility) |
| SIV | yes | yes | **yes** | nonce reuse degrades confidentiality for identical messages only |
| GCM-SIV | yes | yes | **yes** | nonce exactly 12 bytes |
| ChaCha20-Poly1305 | yes | yes | no | nonce exactly 12 bytes |
| XChaCha20-Poly1305 | yes | yes | no | nonce exactly 24 bytes; a random nonce is safe |
| **XTS** | yes | **no** | — | **a modified ciphertext silently decrypts to modified plaintext** |
| CBC/CTR/OFB/CFB | yes | **no** | — | no authentication |
| ECB | **no** | no | — | identical plaintext blocks produce identical ciphertext blocks |

### XTS has no authentication

```c
/* an attacker flips one bit of the ciphertext */
ct[100] ^= 0x01;

/* decryption succeeds and the corresponding plaintext bit is flipped. No error. */
st = aead_xts_decrypt_unit(&k1, &k2, idx, 0, ct, len, pt, len);
assert(st == AEAD_OK);
```

**Do not use XTS where integrity matters.** XTS targets disk encryption
(sector-level), where integrity is handled by a layer above (for example
dm-integrity).

### SIV's determinism

```c
/* same key, same plaintext, same AAD: two encryptions give the same ciphertext
 * and tag */
aead_siv_seal(&sk, nonce, nlen, aad, alen, pt, pt_len, ct1, len, tag1, 16);
aead_siv_seal(&sk, nonce, nlen, aad, alen, pt, pt_len, ct2, len, tag2, 16);
assert(memcmp(ct1, ct2, pt_len) == 0);
assert(memcmp(tag1, tag2, 16) == 0);
```

**Impact**: an observer can tell "these two messages are the same".
**No impact**: authenticity (forgery still requires the key).

**That is why SIV is the recommended construction when nonce uniqueness cannot be
guaranteed.**

---

## The one-time key rule (Poly1305)

Poly1305's security depends entirely on "one key authenticates one message".
Authenticating two messages under the same key leaks enough information to forge
tags for arbitrary messages.

The library enforces this structurally (`update` after `final` returns
`AEAD_ERR_STATE`), but it does **not** stop you from re-initialising with the same
key bytes.

**In ChaCha20-Poly1305 this is not an issue**: the Poly1305 key is derived from the
first 32 bytes of the ChaCha20 keystream, and each message has a different nonce,
so the key is naturally unique.

---

## ABI safety

```c
if (aead_check_abi() != AEAD_OK) {
    /* header/library version mismatch */
    return 1;
}
```

**Call it once in `main()`, before allocating any context.** It is the only way to
detect a version mismatch. Without it that class of error surfaces as memory
corruption.

Every context records `AEAD_ABI_VERSION` in its header, so a mismatch yields
`AEAD_ERR_ABI_MISMATCH` instead of an out-of-bounds read.

---

## Context-corruption detection

Every context header carries a magic and a kind:

```c
aead_key k;
/* uninitialised */
aead_aes_encrypt_block(&k, in, out);    /* AEAD_ERR_CTX_CORRUPT, not a crash */
```

- `AEAD_ERR_CTX_CORRUPT` (-17): magic/kind mismatch
- `AEAD_ERR_ABI_MISMATCH` (-18): different ABI revision
- `AEAD_ERR_STATE` (-4): the context is valid but the state is wrong (for example,
  an SM4 key passed to an AES entry point)

**These three differ.** Confusing `CTX_CORRUPT` with `STATE` leads to a wrong
diagnosis.

---

## No silent fallback

```c
/* the CPU does not support AVX-512 */
st = aead_backend_force(AEAD_BACKEND_AVX512);
assert(st == AEAD_ERR_BACKEND_UNAVAILABLE);    /* not "fall back to soft" */
```

A silent fallback would silently invalidate a security assumption ("I am on the
constant-time path"). So forcing an unavailable backend is an error.

---

## Checklist

Before putting this library into production:

- [ ] call `aead_check_abi()` in `main()`
- [ ] have an explicit nonce strategy (counter or 96-bit random for GCM; 96-bit random for ChaCha20; 192-bit random is safe for XChaCha20)
- [ ] use SIV/GCM-SIV where nonce uniqueness cannot be guaranteed
- [ ] do not use XTS / CBC / CTR / OFB / CFB / ECB where integrity matters
- [ ] never consume streaming-decrypt output before `final`, or use the two-pass recipe
- [ ] explicitly zeroise every secret key, shared secret and plaintext buffer
- [ ] confirm SM4's constant-time requirement (GFNI / NEON), or accept non-constant time
- [ ] satisfy ML-DSA's stack requirement (>= 133 KiB)
- [ ] derive from or directly use ML-KEM's shared secret as an AEAD key
- [ ] check every error code (not just `AEAD_OK`)

---

## See also

- [`aead_common.h`](../api/aead_common.en.md) — status codes and invariants
- [streaming.en.md](streaming.en.md) — the two-pass recipe and fragmentation rules
- [backends.en.md](backends.en.md) — choosing a constant-time backend
- [post-quantum.en.md](post-quantum.en.md) — implicit rejection and no combiner
- `docs/snippets/snippet_security.c` — compilable example

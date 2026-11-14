# Post-quantum: ML-KEM and ML-DSA

English | [简体中文](post-quantum.zh.md)

---

## Overview

| Algorithm | Standard | Purpose | Header |
| --- | --- | --- | --- |
| ML-KEM-512/768/1024 | FIPS-203 | key encapsulation (KEM) | `aead_pq.h` |
| ML-DSA-44/65/87 | FIPS-204 | digital signatures | `aead_pq_sig.h` |

**Neither has a context object.** Every call runs on the caller's stack, and the
caller supplies the output buffers.

---

## ML-KEM: key encapsulation

### Full round trip

```c
#include <aead/aead.h>
#include <aead/aead_pq.h>

enum { PK = 1184, SK = 2400, CT = 1088, SS = 32 };  /* ML-KEM-768 */
uint8_t pk[PK], sk[SK], ct[CT], ss_send[SS], ss_recv[SS];

/* Receiver generates a key pair */
aead_pq_mlkem_keygen(AEAD_PQ_KEM_MLKEM_768, pk, sizeof(pk), sk, sizeof(sk));

/* Sender encapsulates: (ciphertext, shared secret) */
aead_pq_mlkem_encaps(AEAD_PQ_KEM_MLKEM_768, pk, sizeof(pk), ct, sizeof(ct),
                     ss_send);

/* Receiver decapsulates: the same shared secret */
aead_pq_mlkem_decaps(AEAD_PQ_KEM_MLKEM_768, ct, sizeof(ct), sk, sizeof(sk),
                     ss_recv);

assert(memcmp(ss_send, ss_recv, SS) == 0);

/* Zeroise the secret key when done (the library will not do it) */
aead_secure_zero(sk, sizeof(sk));
```

Compilable example: `docs/snippets/snippet_pq.c`.

### Sizes

| Parameter set | pk | sk | ct | ss |
| --- | --- | --- | --- | --- |
| ML-KEM-512 | 800 | 1632 | 768 | 32 |
| ML-KEM-768 | 1184 | 2400 | 1088 | 32 |
| ML-KEM-1024 | 1568 | 3168 | 1568 | 32 |

Query them with `aead_pq_kem_public_key_bytes()` etc.; do not hard-code.

### Key point: an invalid ciphertext is not an error

```c
/* Attacker tampers with the ciphertext */
ct[0] ^= 0x01;

st = aead_pq_mlkem_decaps(AEAD_PQ_KEM_MLKEM_768, ct, sizeof(ct), sk, sizeof(sk),
                          ss_recv);
assert(st == AEAD_OK);   /* NOT an error! */
/* ss_recv is now a pseudorandom key, different from ss_send */
```

**Why**: returning an error would leak whether the ciphertext was valid. An
attacker can construct candidate ciphertexts and watch the error code to recover
information about the private key. FIPS-203 7.3 therefore mandates **implicit
rejection**: decapsulation proceeds normally, and a failed check produces a
pseudorandom key instead of an error.

### Correct usage

```c
uint8_t ss[32];
aead_pq_mlkem_decaps(AEAD_PQ_KEM_MLKEM_768, ct, sizeof(ct), sk, sizeof(sk), ss);

/* Feed ss into an AEAD */
aead_key key;
aead_key_init(&key, AEAD_CIPHER_AES_256, ss, 32);   /* or derive via HKDF */

/* Decrypt. If the ciphertext was invalid, ss is wrong and AEAD authentication
 * fails. */
st = aead_gcm_open(&key, nonce, 12, aad, aad_len, ct_msg, ct_msg_len,
                   pt, pt_cap, tag, 16);
if (st == AEAD_ERR_AUTH_FAILED) {
    /* This is the only signal that should reach the peer, and it does not
     * distinguish "invalid KEM ciphertext" from "tampered message". */
}

aead_secure_zero(ss, sizeof(ss));
aead_key_clear(&key);
```

### Deterministic entry points (for KATs)

```c
uint8_t d[32], z[32], m[32];
aead_pq_mlkem_keygen_derand(AEAD_PQ_KEM_MLKEM_768, d, z, pk, sizeof(pk), sk,
                            sizeof(sk));
aead_pq_mlkem_encaps_derand(AEAD_PQ_KEM_MLKEM_768, pk, sizeof(pk), m,
                            ct, sizeof(ct), ss);
```

**For KAT reproduction only.** Use the randomised versions in production. `d`,
`z` and `m` come from CAVP vector files.

---

## ML-DSA: signatures

### Full round trip

```c
#include <aead/aead.h>
#include <aead/aead_pq_sig.h>

enum { PK = 1952, SK = 4032, SIG = 3309 };  /* ML-DSA-65 */
uint8_t pk[PK], sk[SK], sig[SIG];
uint8_t message[32] = { /* ... */ };
size_t sig_len = 0;

aead_pq_mldsa_keygen(AEAD_PQ_SIG_MLDSA_65, pk, sizeof(pk), sk, sizeof(sk));

/* hedged signing (recommended) */
aead_pq_mldsa_sign(AEAD_PQ_SIG_MLDSA_65, sk, sizeof(sk), message,
                   sizeof(message), NULL, 0, sig, sizeof(sig), &sig_len);

/* verify */
aead_status st = aead_pq_mldsa_verify(AEAD_PQ_SIG_MLDSA_65, pk, sizeof(pk),
                                      message, sizeof(message), NULL, 0, sig,
                                      sig_len);
assert(st == AEAD_OK);

/* tamper with the message */
message[0] ^= 0x01;
st = aead_pq_mldsa_verify(AEAD_PQ_SIG_MLDSA_65, pk, sizeof(pk), message,
                          sizeof(message), NULL, 0, sig, sig_len);
assert(st == AEAD_ERR_AUTH_FAILED);   /* not a structural error */

aead_secure_zero(sk, sizeof(sk));
```

Compilable example: `docs/snippets/snippet_pq.c`.

### Sizes

| Parameter set | pk | sk | sig |
| --- | --- | --- | --- |
| ML-DSA-44 | 1312 | 2560 | 2420 |
| ML-DSA-65 | 1952 | 4032 | 3309 |
| ML-DSA-87 | 2592 | 4896 | 4627 |

### An invalid signature is `AEAD_ERR_AUTH_FAILED`

```c
st = aead_pq_mldsa_verify(...);
if (st == AEAD_ERR_AUTH_FAILED) {
    /* Invalid signature: mismatching challenge, out-of-range z, malformed hint
     * encoding -- all the same code. */
}
```

**Do not subdivide it.** Subdividing would give an attacker a side channel to
probe which part of the signature was wrong.

### Hedged versus deterministic

| Mode | Function | Use |
| --- | --- | --- |
| hedged (recommended) | `aead_pq_mldsa_sign` | production. Signing the same message twice produces different outputs, resisting side channels and fault injection |
| deterministic | `aead_pq_mldsa_sign_derand` with all-zero `rnd` | reproducible test vectors |

### `ctx` is domain separation

```c
/* One key for two protocols: distinguish them with ctx */
aead_pq_mldsa_sign(a, sk, sk_len, msg, msg_len,
                   (const uint8_t *)"protocol-A", 10, sig, sig_cap, &sig_len);

aead_pq_mldsa_sign(a, sk, sk_len, msg, msg_len,
                   (const uint8_t *)"protocol-B", 10, sig, sig_cap, &sig_len);
```

`ctx_len` is at most 255. An empty context means **no** domain separation.

### HashML-DSA (pre-hash)

```c
/* For large messages: hash first, so the whole message need not be in memory */
aead_pq_mldsa_hash_sign(AEAD_PQ_SIG_MLDSA_65, sk, sk_len, msg, msg_len,
                        ctx, ctx_len, sig, sig_cap, &sig_len);
aead_pq_mldsa_hash_verify(AEAD_PQ_SIG_MLDSA_65, pk, pk_len, msg, msg_len,
                          ctx, ctx_len, sig, sig_len);
```

**Do not mix**: pure ML-DSA and HashML-DSA signatures do not verify against each
other.

### Stack requirements

| Parameter set | keygen | sign | verify |
| --- | --- | --- | --- |
| ML-DSA-44 | ~40 KiB | ~50 KiB | ~40 KiB |
| ML-DSA-65 | ~60 KiB | ~80 KiB | ~60 KiB |
| ML-DSA-87 | ~105 KiB | **~133 KiB** | ~100 KiB |

A default Linux thread stack is usually 8 MiB, which is fine. **Embedded or custom
small-stack threads must be enlarged explicitly.**

---

## Security notes (read these)

### 1. No hybrid combiner

ML-KEM gives you a shared secret. Combining classical ECDH with ML-KEM output
(for example `HKDF(ecdh_secret || mlkem_secret)`) is **the caller's job**.

The library deliberately does not do it, because the combiner's correctness
depends on protocol context (who is the sender, whose keys are which, whether a
transcript hash is included, and so on). A "generic" combiner is easy to get
wrong in a specific protocol.

### 2. No local reference implementation to compare against

Correctness rests on the official FIPS KATs (`post-quantum-cryptography/KAT`).

**What that means**: an implementation that only passes self-consistency tests
(encaps then decaps yields the same secret) can still be **completely wrong** --
it may not interoperate with anything. This library's KAT tests compare
byte-for-byte against NIST vectors, which is the only correctness evidence.

### 3. No Montgomery/Barrett optimisation

Measured at roughly 2x slower than an optimised implementation (such as liboqs'
AVX2 build). A known, deliberate trade-off: correctness and constant time first,
speed afterwards.

### 4. The secret key must be zeroised

The library does not do it for you (there is no context object to clean up):

```c
aead_secure_zero(sk, sizeof(sk));
```

### 5. ML-DSA signing is not constant time

The rejection-sampling loop depends on secret values. If the threat model includes
a local timing attacker and the signing key is on a path the attacker can trigger,
this scheme is unsuitable.

Verification is constant time (there is no secret).

### 6. No built-in CSPRNG

The randomised `keygen` / `encaps` / `sign` use an internal CSPRNG hook. **The
library embeds no RNG**: a crypto library should not guess where entropy comes
from. A production build needs the caller to supply a system entropy source.

If the hook is not populated, those functions return `AEAD_ERR_INTERNAL`.

---

## Performance

Measured on the reference machine (TSC cycles, median, variation up to +/-20%):

### ML-KEM

| Parameter set | keygen | encaps | decaps |
| --- | --- | --- | --- |
| ML-KEM-512 | 85 850 | 107 025 | 146 025 |
| ML-KEM-768 | 159 475 | 137 225 | 177 874 |
| ML-KEM-1024 | 192 525 | 202 050 | 254 100 |

### ML-DSA

| Parameter set | keygen | sign | verify |
| --- | --- | --- | --- |
| ML-DSA-44 | 188 700 | 443 875 | 190 150 |
| ML-DSA-65 | 316 825 | 648 100 | 468 925 |
| ML-DSA-87 | 759 775 | 799 600 | 523 075 |

---

## See also

- [`aead_pq.h`](../api/aead_pq.en.md) — full ML-KEM reference
- [`aead_pq_sig.h`](../api/aead_pq_sig.en.md) — full ML-DSA reference
- [security.en.md](security.en.md) — security model
- [performance.md](../performance.md) — full performance data
- `docs/snippets/snippet_pq.c` — compilable example

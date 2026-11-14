# Quick start

English | [简体中文](quickstart.zh.md)

---

## Minimal working example

### C

Complete compilable version: `docs/snippets/snippet_c_quickstart.c`
(compiled and executed by `scripts/check-doc-snippets.sh`).

```c
#include <aead/aead.h>
#include <stdio.h>
#include <string.h>

int main(void)
{
    uint8_t key_bytes[16] = { /* your key */ };
    uint8_t nonce[12]     = { /* unique per message */ };
    uint8_t aad[16]       = { /* associated data */ };
    uint8_t plaintext[64] = { /* plaintext */ };
    uint8_t ciphertext[64];
    uint8_t recovered[64];
    uint8_t tag[16];
    aead_key key;
    aead_status st;

    /* 1. Expand the key. Every AES mode and AEAD shares this one context. */
    st = aead_key_init(&key, AEAD_CIPHER_AES_128, key_bytes, sizeof(key_bytes));
    if (st != AEAD_OK) {
        fprintf(stderr, "key_init: %s\n", aead_status_str(st));
        return 1;
    }

    /* 2. Encrypt. */
    st = aead_gcm_seal(&key, nonce, sizeof(nonce), aad, sizeof(aad), plaintext,
                       sizeof(plaintext), ciphertext, sizeof(ciphertext), tag,
                       sizeof(tag));
    if (st != AEAD_OK) {
        fprintf(stderr, "seal: %s\n", aead_status_str(st));
        aead_key_clear(&key);
        return 1;
    }

    /* 3. Decrypt. On authentication failure the whole out buffer is zeroised. */
    st = aead_gcm_open(&key, nonce, sizeof(nonce), aad, sizeof(aad), ciphertext,
                       sizeof(ciphertext), recovered, sizeof(recovered), tag,
                       sizeof(tag));
    if (st != AEAD_OK) {
        fprintf(stderr, "open: %s\n", aead_status_str(st));
        aead_key_clear(&key);
        return 1;
    }

    /* 4. Wipe when done. */
    aead_key_clear(&key);
    return 0;
}
```

### C++

Complete compilable version: `docs/snippets/snippet_cpp_quickstart.cpp`.

```cpp
#include <aead/aead.hpp>
#include <cstdio>
#include <cstring>

int main()
{
    std::uint8_t key_bytes[16];
    std::uint8_t nonce[12];
    std::uint8_t plaintext[64];
    std::uint8_t ciphertext[64];
    std::uint8_t recovered[64];
    std::uint8_t tag[16];

    /* 1. RAII key: zeroised automatically at end of scope. */
    aead::key key;
    aead_status st =
        aead::key_init(key, AEAD_CIPHER_AES_128, key_bytes, sizeof(key_bytes));
    if (st != AEAD_OK) {
        return 1;
    }

    /* 2. Bind (key, mode, tag length) into a facade. It owns nothing. */
    aead::aead_cipher gcm = aead::aead_cipher::of(key, AEAD_MODE_GCM, 16);

    st = gcm.seal(nonce, sizeof(nonce), nullptr, 0, plaintext,
                  sizeof(plaintext), ciphertext, sizeof(ciphertext), tag,
                  sizeof(tag));
    if (st != AEAD_OK) {
        return 1;
    }

    st = gcm.open(nonce, sizeof(nonce), nullptr, 0, ciphertext,
                  sizeof(ciphertext), recovered, sizeof(recovered), tag,
                  sizeof(tag));
    if (st != AEAD_OK) {
        return 1;
    }

    return 0; /* aead::key is destroyed and zeroised here */
}
```

---

## The things that matter

### 1. `aead_key` serves every mode of one cipher

After a single `aead_key_init(&key, AEAD_CIPHER_AES_256, ...)`, GCM, CCM, EAX,
OCB, CBC, CTR, XTS and CMAC can all use the same `key`. There is no per-mode
re-expansion.

The reason: the key schedule lives in `aead_key`, and `aead_key` computes
**eagerly** at init every per-mode constant it needs (GCM's H, OCB's L_*, CMAC's
K1/K2). That is why a `const aead_key *` is genuinely immutable and shareable
across threads.

### 2. SIV and ChaCha20-Poly1305 need different key types

| Mode | Key type |
| --- | --- |
| GCM / CCM / EAX / OCB / SM4-GCM / SM4-CCM | `aead_key` |
| SIV / GCM-SIV | `aead_siv_key` (two keys, `key_len` = 2 x key size) |
| ChaCha20-Poly1305 / XChaCha20-Poly1305 | raw 32 bytes (**not** an `aead_key`) |

ChaCha20 has no key schedule, so it does not take an `aead_key`. The C++ facade
uses `aead::aead_cipher::of_raw(key32, mode, tag_len)`.

### 3. Nonce length is a mode constraint, not a suggestion

| Mode | Nonce length |
| --- | --- |
| GCM | 1..2^32-1 (12 is the fast path) |
| CCM | 7..13 |
| EAX | 1..2^32-1 |
| OCB | 1..15 |
| SIV | any, including 0 |
| GCM-SIV | **exactly 12** |
| ChaCha20-Poly1305 | **exactly 12** |
| XChaCha20-Poly1305 | **exactly 24** |

A wrong length is `AEAD_ERR_NONCE_LEN`, not a silent acceptance.

### 4. A failed one-shot decrypt zeroises the whole output buffer

```c
st = aead_gcm_open(&key, nonce, 12, NULL, 0, ct, ct_len, out, out_cap, tag, 16);
if (st == AEAD_ERR_AUTH_FAILED) {
    /* out[0 .. out_cap) is all zero. No need to clear it yourself. */
}
```

It zeroises `out_cap` rather than `in_len`, because the same buffer may hold
stale plaintext from a previous operation that an observer could recover.

**Other errors do not zeroise**, because all validation happens before the first
write and `out` was never touched.

### 5. Authentication failure is `AEAD_ERR_AUTH_FAILED`; do not subdivide it

Tag mismatch, tampered AAD, tampered ciphertext -- all return
`AEAD_ERR_AUTH_FAILED`. This is deliberate: subdividing would create a side
channel.

Likewise, a PKCS#7 padding error also returns `AEAD_ERR_AUTH_FAILED`, so a caller
cannot accidentally build a padding oracle.

### 6. `AEAD_ERR_AUTH_FAILED` is not `AEAD_ERR_CTX_CORRUPT`

- `AEAD_ERR_AUTH_FAILED` (-15): data is untrustworthy but structurally valid.
- `AEAD_ERR_CTX_CORRUPT` (-17): the context itself is not a valid context
  (magic/kind mismatch).

Confusing the two turns a forgery rejection into an internal error. **A
default-constructed `aead::key` passed to `aead_aes_encrypt_block()` returns
`AEAD_ERR_CTX_CORRUPT`, not `AEAD_ERR_STATE`** -- because the all-zero context's
magic does not match.

---

## Build and link

```sh
bash scripts/build-wsl.sh release native
```

CMake:

```cmake
find_package(aead REQUIRED)
target_link_libraries(myapp PRIVATE aead::aead)     # C
target_link_libraries(myapp PRIVATE aead::cxx)      # C++ (pulls in aead)
```

Manual:

```sh
gcc -std=c99 -Iinclude myapp.c build/wsl-release-native/libaead.a
g++ -std=c++11 -Iinclude myapp.cpp build/wsl-release-native/libaead.a
```

**C++ needs no extra object file**: `aead.hpp` is header-only.

---

## The first thing your program should do

```c
if (aead_check_abi() != AEAD_OK) {
    /* Header/library version mismatch. Exit before allocating any context. */
}
```

It is the only way to detect a header/library mismatch; without it that class of
error surfaces as memory corruption.

Optional:

```c
aead_init();           /* pay the CPUID cost at a deterministic point */
aead_selftest_all();   /* run the KATs of every compiled backend */
```

Neither is **required**: every entry point initialises lazily.

---

## Next

- [streaming.en.md](streaming.en.md) — handling messages larger than memory
- [backends.en.md](backends.en.md) — controlling which backend is used
- [security.en.md](security.en.md) — security model and failure semantics
- [digests.en.md](digests.en.md) — digests and XOFs
- [post-quantum.en.md](post-quantum.en.md) — ML-KEM / ML-DSA

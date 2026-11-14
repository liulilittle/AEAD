# aead — zero-dependency AEAD library

[简体中文](README.zh.md) | English

---

## What this is

`aead` is a C99 cryptography library providing authenticated encryption (AEAD),
block-cipher modes, digests, MACs, key derivation and post-quantum algorithms.
It has **no third-party dependencies**, never calls `malloc`, never reads the
environment in a default build, and never calls `abort`/`exit`.

Every context is a **fixed-size public struct**, allocated by value on the
caller's stack. There is no hidden allocation and no mandatory global
initialisation step.

---

## Features

| Category | Contents |
| --- | --- |
| AEAD | AES-GCM, AES-CCM, AES-EAX, AES-OCB, AES-SIV, AES-GCM-SIV, ChaCha20-Poly1305, XChaCha20-Poly1305, SM4-GCM, SM4-CCM |
| Block modes | ECB, CBC, CFB128, OFB, CTR (AES and SM4), XTS + ciphertext stealing |
| Block primitives | AES-128/192/256, SM4 |
| Stream cipher | ChaCha20, XChaCha20, HChaCha20 |
| MAC | HMAC-SHA256, CMAC-AES, CMAC-SM4, Poly1305, GHASH, POLYVAL |
| Digests | MD5, SHA-1, SHA-224/256/384/512, SHA-512/224, SHA-512/256, SHA3-224/256/384/512, SHAKE128/256, BLAKE2b, BLAKE2s (16 total) |
| KDF | HKDF-SHA256 (extract + expand, including streaming expand) |
| Post-quantum | ML-KEM-512/768/1024 (FIPS-203), ML-DSA-44/65/87 (FIPS-204), SLH-DSA 12 parameter sets (FIPS-205) |
| C++ | `include/aead/aead.hpp`, header-only, C++11 and newer, zero-overhead RAII |
| Backends | soft, AES-NI, AVX2, VAES, AVX-512, GFNI, AArch64 NEON/CE |

---

## Platform support

| Platform | Status |
| --- | --- |
| x86-64 Linux (GCC / Clang) | Tested |
| x86-64 Windows (MSVC) | Tested (`/W4 /WX`) |
| AArch64 Linux (GCC / Clang cross-compile + QEMU) | Tested |
| s390x (big-endian) | Built and endian-verified |
| Strict C99 | Required (`-std=c99`, no GNU extensions) |

Context sizes are identical on ILP32, LP64 and LLP64: structs contain only
`uint8_t[N]` and fixed-width scalars. See [PORTABILITY.md](PORTABILITY.md).

---

## Quick start

### C

```c
#include <aead/aead.h>

uint8_t key_bytes[16], nonce[12], tag[16];
aead_key key;
aead_status st = aead_key_init(&key, AEAD_CIPHER_AES_128, key_bytes, 16);
if (st != AEAD_OK) { /* handle */ }

st = aead_gcm_seal(&key, nonce, 12, NULL, 0, pt, pt_len, ct, ct_cap, tag, 16);
aead_key_clear(&key);
```

### C++

```cpp
#include <aead/aead.hpp>

aead::key key;
aead_status st = aead::key_init(key, AEAD_CIPHER_AES_128, key_bytes, 16);
aead::aead_cipher gcm = aead::aead_cipher::of(key, AEAD_MODE_GCM, 16);
st = gcm.seal(nonce, 12, aad, aad_len, pt, pt_len, ct, ct_cap, tag, 16);
// aead::key zeroises itself at end of scope
```

Complete, compilable examples live in `docs/snippets/` and are compiled and
executed by `scripts/check-doc-snippets.sh`. See
[guide/quickstart.en.md](guide/quickstart.en.md).

---

## Build

```sh
bash scripts/build-wsl.sh release native          # GCC, native x86-64
bash scripts/build-wsl.sh release native --compiler clang
bash scripts/build-wsl.sh release aarch64         # cross + QEMU
ctest --test-dir build/wsl-release-native --output-on-failure
```

CMake targets:

| Target | Description |
| --- | --- |
| `aead` | static library (C99) |
| `aead::aead` | alias of the above |
| `aead_shared` | shared library (`-DAEAD_BUILD_SHARED=ON`) |
| `aead_cxx` | header-only C++11 INTERFACE target, links `aead` automatically |
| `aead::cxx` | alias of the above |

See [build.md](build.md).

---

## Performance summary

TSC cycles/byte at 64 KiB on the reference machine (AMD Ryzen 9 7945HX, WSL2),
same-process A/B against OpenSSL 3.0.13. **Full tables and methodology are in
[performance.md](performance.md).**

The Ratio column is **throughput(ours)/throughput(OpenSSL)**, so above 1.00 means
we are FASTER. The cpb columns are TSC cycles per byte (lower is better).

| Algorithm | Ours cpb | OpenSSL cpb | Ratio | |
| --- | --- | --- | --- | --- |
| AES-128-CTR | 0.124 | 0.202 | **1.63x** | faster |
| AES-128-CBC encrypt | 1.302 | 1.292 | 0.99x | parity (serial mode) |
| AES-128-CBC decrypt | 0.109 | 0.163 | **1.49x** | faster |
| AES-128-XTS | 0.174-0.194 | 0.197-0.330 | **1.15-1.37x** | faster |
| AES-128-GCM | 0.214 | 0.157 | **0.70x** | slower |
| ChaCha20-Poly1305 | 0.497 | 0.519 | **1.04x** | faster |
| SM4-CTR (GFNI 16-way) | — | — | **6.57x** | faster |
| SHA-256 | 1.11 | 1.13 | **1.02x** | parity |
| BLAKE2b | 1.87-2.07 | 2.06-2.25 | **1.08-1.11x** | faster |
| SHA-512 | 3.42-3.69 | 2.29-2.52 | 0.66-0.68x | slower |
| SHA3-256 | 6.40 | 4.15 | 0.65x | slower |
| SHA3-512 | 12.74 | 7.85 | 0.62x | slower |
| MD5 | 3.24 | 2.69 | 0.83x | slower |
| SHA-1 | 1.16 | 1.07 | 0.92x | slower |
| BLAKE2s | 6.09 | 3.82 | 0.63x | slower |

**Limitations you must know:**

- **AES-GCM is 1.40x slower than OpenSSL (0.214 vs 0.157 cpb).** GHASH and CTR
  are two separate passes in our fused kernel because a 32-block group needs 27
  live zmm against 32 architectural registers, so it spills and the two streams
  serialise -- measured overlap is 1.4% against OpenSSL's 44%. Three
  restructurings were tried and measured; all were worse. GHASH alone is 1.24x and
  CTR alone is 1.6x faster than OpenSSL, so the fusion is the whole gap. (This was
  a 1500x defect earlier, then 2.14x, because `gcm_ghash_block()` once called
  `aead_ghash_soft()` directly and bypassed the backend dispatch table.)
- **The standalone `aead_chacha20_*` API now dispatches through the backend**
  (0.14 cpb measured), matching the fused ChaCha20-Poly1305 path instead of the
  5.7 cpb pure-software path it used to take.
- **SHA-512 family is ~0.66-0.68x OpenSSL.** This was verified architectural
  rather than assumed: a 2-stream interleaved prototype measured 1.00-1.03x,
  because on this host the two integer ALUs are already saturated by one stream, so
  there is no idle issue slot for a second. `-mbmi2` (`rorx` instead of 480 `ror`
  per block) is worth 1.2%, not enough to justify a third ISA tier.
- **SHA3/SHAKE ~0.56–0.66x**, **MD5 ~0.83x**, **SHA-1 ~0.90x**,
  **BLAKE2s ~0.63x**.
- **ML-KEM / ML-DSA have no local reference implementation to compare against**;
  correctness rests on the official FIPS KATs. No Montgomery/Barrett
  optimisation, so roughly 2x slower than an optimised implementation.
- **The SM4 portable path uses table lookups (not constant time)**; only the
  GFNI and AArch64 SM4E paths are constant time. **The AES portable path has no
  tables and is constant time.**

---

## Documentation

| Document | Contents |
| --- | --- |
| [guide/quickstart](guide/quickstart.en.md) | minimal working example |
| [guide/streaming](guide/streaming.en.md) | streaming and fragmentation rules |
| [guide/backends](guide/backends.en.md) | fallback ladder, forcing a backend, CPU feature table |
| [guide/post-quantum](guide/post-quantum.en.md) | ML-KEM / ML-DSA usage and caveats |
| [guide/digests](guide/digests.en.md) | digest library and XOF |
| [guide/security](guide/security.en.md) | security model, constant time, zeroisation, errors |
| [api/](api/) | per-header reference for all 27 public headers |
| [build.md](build.md) | build and test |
| [performance.md](performance.md) | performance report and methodology |
| [PORTABILITY.md](PORTABILITY.md) | portability and endianness guarantees |

---

## Security model in brief

- **No weak-key or nonce-reuse detection**: both are the caller's job, and the
  library cannot do them (it is stateless).
- **A failed one-shot decrypt zeroises the entire output buffer**, not just
  `in_len` bytes.
- **Streaming decrypt output is tentative** until `final_decrypt()` returns
  `AEAD_OK`. Use the one-shot API or the two-pass `AEAD_FLAG_VERIFY_ONLY`
  recipe when plaintext must never be observable on failure.
- **SIV is deterministic**: nonce reuse degrades confidentiality for identical
  messages only, never authenticity.
- **XTS provides no authentication**: a modified ciphertext silently decrypts
  to modified plaintext.
- **ML-DSA signing is not constant time** (the rejection-sampling loop depends
  on secret values).

See [guide/security.en.md](guide/security.en.md).

---

## License

CC0-1.0 (copyright waived). Each source file carries the declaration.

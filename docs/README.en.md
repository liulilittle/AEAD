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

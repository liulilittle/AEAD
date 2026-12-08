# AEAD

[English](docs/README.en.md) | [简体中文](docs/README.zh.md)

A zero-dependency, high-performance C99 cryptography library. No third-party
libraries, no `malloc`, no environment reads, no `abort`/`exit`. Every context
is a fixed-size public struct allocated on the caller's stack.

- AEAD: AES-GCM/CCM/EAX/OCB/SIV, AES-GCM-SIV, ChaCha20-Poly1305, XChaCha20-Poly1305, SM4-GCM/CCM
- Block modes: ECB, CBC, CFB128, OFB, CTR, XTS
- Digests: MD5, SHA-1/2/3, SHAKE, BLAKE2b/2s
- MAC / KDF: HMAC, CMAC, Poly1305, GHASH, POLYVAL, HKDF
- Post-quantum: ML-KEM (FIPS-203), ML-DSA (FIPS-204), SLH-DSA (FIPS-205)
- C++11 header-only wrapper; x86-64 / AArch64 / s390x / RISC-V / PowerPC / MIPS64 / LoongArch backends

## Build and test

```sh
bash scripts/build-wsl.sh release native
ctest --test-dir build/wsl-release-native --output-on-failure
```

See [docs/README.en.md](docs/README.en.md) for the full feature list, quick
start, platform support, security model and documentation index.

Licensed under CC0-1.0 (copyright waived).

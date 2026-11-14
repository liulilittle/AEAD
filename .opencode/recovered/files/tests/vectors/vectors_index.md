# 向量索引 / Vector index

本文件逐文件说明 `tests/vectors/kat_*.h` 的来源、条数与覆盖维度。
每条向量的 `id` 字段都指回这里的出处；生成脚本 `scripts/gen-kats.py`
在写入头文件**之前**会用独立实现重算每一条，任何不一致立即中止。
This file documents the provenance, count and coverage of every
`tests/vectors/kat_*.h`. The `id` field of each vector points back to an entry
here. `scripts/gen-kats.py` recomputes every vector with an independent
implementation **before** writing the header and aborts on any mismatch.

## 总览 / Summary

| 文件 | 条数 | 主要来源 | 独立复核者 |
|---|---:|---|---|
| `kat_aes.h` | 18 | FIPS-197 附录 C；NIST SP 800-38A 附录 F | OpenSSL 3.0.13 |
| `kat_aes_xts.h` | 20 | NIST CAVP `XTSGenAES128/256.rsp` | OpenSSL 3.0.13 |
| `kat_gcm.h` | 18 | McGrew-Viega GCM 规范附录 B | OpenSSL 3.0.13 |
| `kat_ccm.h` | 4 | NIST SP 800-38C 附录 C | OpenSSL 3.0.13 |
| `kat_eax.h` | 9 | Bellare-Rogaway-Wagner EAX 论文附录 G | pycryptodome 4.1.0 |
| `kat_ocb.h` | 17 | RFC 7253 附录 A | pycryptodome 4.1.0 |
| `kat_siv.h` | 2 | RFC 5297 附录 A.1 / A.2 | OpenSSL 3.0.13 |
| `kat_gcmsiv.h` | 44 | RFC 8452 附录 C.1 / C.2 | `cryptography` 50.0.2 |
| `kat_sm4.h` | 4 | GB/T 32907-2016 附录 A；RFC 8998 附录 A | OpenSSL 3.0.13（SM4）；`cryptography`（SM4-GCM）；CCM 重建（SM4-CCM） |
| `kat_chacha.h` | 18 | RFC 8439；RFC 7539 附录 A；draft-irtf-cfrg-xchacha-03 | pycryptodome 4.1.0 / `cryptography` |
| `kat_poly1305.h` | 11 | OpenSSL 计算 + RFC 8439 | `cryptography` Poly1305 |
| `kat_sha256.h` | 11 | NIST CAVP `SHA256ShortMsg.rsp`；FIPS 180-2 | hashlib + OpenSSL |
| `kat_hkdf.h` | 3 | RFC 5869 附录 A.1–A.3 | OpenSSL 3.0.13 |
| **合计** | **179** | | |

## 文档获取方式 / How the source documents were obtained

全部在 WSL Ubuntu-24.04 内用 `curl` 抓取（有网络），存到 `/tmp/aead-docs/`。
`$ROOT/.opencode/tmp/aead-docs/`（仓库内临时目录，禁止系统 TEMP）。
All were fetched with `curl` inside WSL Ubuntu-24.04 (network was available)
All were fetched with `curl` inside WSL Ubuntu-24.04 (network was available)
into `$ROOT/.opencode/tmp/aead-docs/` (in-repo temp dir; the system TEMP is
banned by AGENTS.md); `scripts/gen-kats.py` reads that directory via
`AEAD_DOCS`.
mkdir -p /tmp/aead-docs && cd /tmp/aead-docs
```bash
mkdir -p /tmp/aead-docs && cd /tmp/aead-docs
for r in rfc8439 rfc7539 rfc5297 rfc8452 rfc7253 rfc5869 rfc8998 rfc6234; do
    curl -sS -O https://www.rfc-editor.org/rfc/$r.txt
for r in rfc8439 rfc7539 rfc5297 rfc8452 rfc7253 rfc5869 rfc8998 rfc6234; do
    curl -sS -O https://www.rfc-editor.org/rfc/$r.txt
     https://www.ietf.org/archive/id/draft-irtf-cfrg-xchacha-03.txt
curl -sSL -o xchacha.txt \
     https://www.ietf.org/archive/id/draft-irtf-cfrg-xchacha-03.txt
curl -sSL -O https://nvlpubs.nist.gov/nistpubs/FIPS/NIST.FIPS.197.pdf
curl -sSL -O https://nvlpubs.nist.gov/nistpubs/Legacy/SP/nistspecialpublication800-38a.pdf
curl -sSL -O https://nvlpubs.nist.gov/nistpubs/Legacy/SP/nistspecialpublication800-38c.pdf
curl -sSL -O https://nvlpubs.nist.gov/nistpubs/Legacy/SP/nistspecialpublication800-38a.pdf
curl -sSL -O https://nvlpubs.nist.gov/nistpubs/Legacy/SP/nistspecialpublication800-38c.pdf

# GCM specification (McGrew-Viega) and the EAX paper
curl -sSL -O https://csrc.nist.rip/groups/ST/toolkit/BCM/documents/proposedmodes/gcm/gcm-spec.pdf
curl -sSL -O https://web.cs.ucdavis.edu/~rogaway/papers/eax.pdf

# NIST CAVP test-vector archives
curl -sSL -O https://csrc.nist.gov/CSRC/media/Projects/Cryptographic-Algorithm-Validation-Program/documents/aes/XTSTestVectors.zip
curl -sSL -O https://csrc.nist.gov/CSRC/media/Projects/Cryptographic-Algorithm-Validation-Program/documents/shs/shabytetestvectors.zip
unzip -o -q XTSTestVectors.zip -d xts
unzip -o -q shabytetestvectors.zip -d sha
```


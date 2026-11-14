# SP430 — `aead_soft_selftest` 的 KAT 覆盖审查

## 背景

SP429 候选——soft 后端的 KAT 覆盖。

## 一、排查结论

- **定义**（`src/soft/sha256_soft.c`）：
  - **AES-128 KAT**：key=`000102...0f`、pt=`00112233...ff`、
    ct=`69c4e0d86a7b0430d8cdb78070b4c55a`（FIPS-197 Appendix C.1）；
    encrypt + decrypt 双向验证；
  - **SHA-256 KAT**：`"abc"` →
    `ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad`；
  - 失败路径 `secure_zero` 清零 `rk`/`dig` 后返回 `ERR_INTERNAL`；
- **验证**（Python 计算）：
  - SHA-256("abc") 计算值 == KAT 值 ✓；
  - AES-128 ECB 加密 == FIPS-197 向量 ✓；
- **清零**：`rk`/`dig` 在所有路径（成功/失败）均清零；
- **结论**：**无缺陷**。

## 二、C0

纯审查未改码；ctest rc=0。

## 三、未验证

- 未验证 SM4/ChaCha20/Poly1305 的 soft KAT（由各自 selftest 覆盖）；
- 未验证 `aead_sha256` 的调用签名（SP430 聚焦向量正确性）。

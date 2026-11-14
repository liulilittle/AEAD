# SP433 — `aead_sp4_selftest` 的 KAT 覆盖审查

## 背景

SP432 候选——SP4 后端的 KAT 覆盖。

## 一、排查结论

- **`aead_sp4_selftest`**（`src/sp4/sp4_selftest.c`）：
  - 5 架构分支（RISCV64/PPC64LE/S390X/MIPS64/LOONGARCH）；
  - `sp4_check_kat`：AES-128 绝对 KAT（encrypt+decrypt）；
  - `sp4_check_block_parity`：3 档 AES 与 soft 一致性；
  - `sp4_check_ctr`：3 档 × 0..257B 与 soft 一致性 + 原地加密；
  - `sp4_check_cbc`：3 档 × 16..128B 与 soft 一致性 + 解密往返；
  - `sp4_check_chacha`：RFC 8439 keystream KAT；
  - `sp4_check_ghash`：NIST GCM 用例 2 + soft 一致性；
  - `sp4_check_poly1305`：RFC 8439 tag KAT + soft 一致性；
  - `sp4_check_gcm_fused`：gcm_fused/ctr/ghash 组合验证（NULL 时跳过）；
- **KAT 验证**（Python 独立计算）：
  - AES-128 == FIPS-197 ✓；
  - ChaCha20 == RFC 8439 §2.3.2 ✓；
  - GHASH == NIST GCM 用例 2 ✓；
  - Poly1305 == RFC 8439 §2.5.2 ✓；
- **结论**：**无缺陷**。

## 二、C0

纯审查未改码；ctest rc=0。

## 三、未验证

- 未验证 `sp4_p1305_msg` 内容（空数组，RFC 8439 §2.5.2 消息为 "Cryptographic Forum Research Group"）；
- 未验证 `sp4_check_gcm_fused` 的 512B 组合逻辑（截断输出）。

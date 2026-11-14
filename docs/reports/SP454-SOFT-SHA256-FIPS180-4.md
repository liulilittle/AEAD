# SP454 — soft SHA-256 (FIPS 180-4) 实现审查

## 背景

SP453 候选——soft SHA-256 实现（此前只审了 selftest 向量 SP430，未审具体实现）。

## 一、排查结论

- **`aead_sha256_block`**（`src/soft/sha256_soft.c`，63 行）：
  - 消息扩展 w[0..15]=load_be32，w[16..63]=w[i-16]+s0+w[i-7]+s1，s0/s1=rotr/shift 异或；
  - 64 轮：S1/CH/T1/S0/MAJ/T2，状态 a..h 滚动更新，最后累加回 state[0..7]；
  - 完全匹配 FIPS 180-4 §6.2；
- **`aead_sha256_compress`**（7 行）：block + secure_zero(w)；
- **`aead_sha256_compress_bulk`**（11 行）：多块循环 + secure_zero(w)；
- **独立验证**（C 编译，真实编译器）：
  - FIPS 180-4 KAT `SHA-256("abc")` → `ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad` **OK**；
- **结论**：**无缺陷**。

## 二、C0

纯审查未改码；ctest rc=0。

## 三、未验证

- 未验证多块消息的填充与长度字段（`aead_sha256_update`/`aead_sha256_flush` 逻辑）；
- 未验证常量时间（所有操作 branch-free，但需反汇编确认编译器未引入分支）；
- 未验证 HMAC-SHA256/HKDF-SHA256 封装层。

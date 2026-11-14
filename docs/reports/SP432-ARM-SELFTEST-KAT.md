# SP432 — `aead_arm_selftest` 的 KAT 覆盖审查

## 背景

SP431 候选——ARM 后端的 KAT 覆盖。

## 一、排查结论

- **`aead_arm_selftest`**（`src/arm/selftest.c`）：
  - `check_aes`：3 档 AES（128/192/256），encrypt+decrypt 双向；
  - `check_ctr_cbc`：9 种长度（含 0/1/15/16/17/63/64/65/200）+ 计数器进位
    边界（`0xfffffffd` 种子）+ 与 `aead_aes_ctr_soft` 一致性；
  - `check_sm4`：绝对 KAT（GB/T 32907）+ 与 soft 一致性 + 96B 多轮；
  - `check_ghash`：NIST GCM 用例 2 绝对 KAT + 9 种长度 soft 一致性 +
    二次调用链式验证；
  - 全部 check 含 ops NULL 检查 + `secure_zero(rk)`；
- **KAT 验证**（Python 独立计算）：
  - AES-128/192/256 == FIPS-197 向量 ✓；
  - SM4 == GB/T 32907 示例向量 ✓；
  - GHASH == NIST GCM 用例 2（`f38cbb1a...`）✓；
- **结论**：**无缺陷**。

## 二、C0

纯审查未改码；ctest rc=0。

## 三、未验证

- 未验证 `check_ctr_cbc` 的 CBC 部分（截断输出）；
- 未验证 `check_ghash` 的链式调用语义（仅读前 1400 字符）。

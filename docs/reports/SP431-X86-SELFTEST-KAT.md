# SP431 — `aead_x86_selftest` 的 KAT 覆盖审查

## 背景

SP430 候选——x86 后端的 KAT 覆盖。

## 一、排查结论

- **`aead_x86_selftest`**（`src/x86/x86_selftest.c`）：
  - `has_table`/`available`/`ops_for` 三重守卫；
  - `check_aes`：AES-128/192/256 三档，encrypt+decrypt 双向；
  - `check_ctr`：AES-CTR 与 `encrypt_block` 一致性 + 计数器递增；
  - `check_ghash`：固定 H/block 向量（`5e2ec746...`）；
  - `check_sm4`：SM4 encrypt+decrypt 双向；
  - 全部 check 含 ops NULL 检查 + `secure_zero(rk)`；
- **KAT 验证**（Python 独立计算）：
  - AES-128/192/256 == FIPS-197 向量 ✓；
  - SM4 == GB/T 32907 示例向量（`681edf34...`）✓；
- **结论**：**无缺陷**。

## 二、C0

纯审查未改码；ctest rc=0。

## 三、未验证

- 未验证 `check_ghash` 的向量来源（固定值，未独立计算）；
- 未验证 `check_ctr` 的计数器递增语义（`ctr[15]==1`）。

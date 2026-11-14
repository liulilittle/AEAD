# SP447 — `aead_ct_*` 域审查

## 背景

SP446 候选——ct 域函数。

## 一、排查结论

- **`aead_ct_memcmp`**（`src/core/aead_core.c:158`）：
  - `len==0` → 0（相等）；
  - NULL → 1（不等）；
  - `diff |= pa[i]^pb[i]` 无提前退出；
  - `1 - is_zero(diff)` → 0 相等 / 1 不等；
  - **常量时间**（无分支依赖数据）；
- **`aead_ct_is_zero_u32`**（`src/core/aead_internal.h:343`）：
  - `(v-1) >> 31 & 1` → 1 若 v==0，否则 0；
  - **无分支**；
- **`aead_ct_eq_u8`**（`src/core/aead_internal.h`）：
  - `0 - is_zero(a^b)` → 1 若相等，否则 0；
  - 包装 `is_zero_u32`；
- **调用方**：12 文件（ecc_nist/pq_mldsa/pq_mlkem/pq_slhdsa/rsa_soft/
  sha256_soft 等）；
- **结论**：**无缺陷**（SP345 死代码结论已被推翻）。

## 二、C0

纯审查未改码；ctest rc=0。

## 三、未验证

- 未验证 `aead_ct_memcmp` 的编译器优化是否引入分支（需反汇编）；
- 未验证 `aead_ct_eq_u8` 的调用方（SP345 曾记为死代码）。

# SP411 — `aead_key_dbl` 调用方覆盖与重复实现审查

## 背景

SP410 候选——`aead_key_dbl` 的调用方与实现。

## 一、排查结论

- **`aead_key_dbl`**（`src/core/aead_key.c:37-49`，static）：
  - 字节循环版 GF(2^128) 加倍（msb、mask、`0x87` 约减）；
  - 调用方 2 处：`:170` `dbl(h)→lstar`、`:171` `dbl(lstar)→ldol`；
- **`aead_dbl_128`**（`src/aead/aead_common.c:73-95`，共享）：
  - 64 位版（`hi/lo`、`aead_load_be64`/`store_be64`）；
  - 调用方 15+ 处（OCB/SIV/XTS/CMAC）；
- **语义等价**：8/8 向量（含 all-zero、MSB-only、all-ones、单 bit）；
- **重复实现**：`aead_key.c:28` 已包含 `aead_api_internal.h`
  （`aead_dbl_128` 声明于 `:67`），但 `aead_key_dbl` 未复用；
- **违反规则**：C7-C9"禁止重复知识"；`aead_api_internal.h:60-67`
  注释明确"duplicating it would be a chance for the two copies to
  diverge"；
- **结论**：**缺陷**（重复知识，非功能错误）。

## 二、C0

纯审查未改码；ctest rc=0。

## 三、未验证

- 未验证 `aead_key_dbl` 的字节循环在 `out==in` 时的 in-place 安全性
  （模型分析为安全，但非实测）；
- 未验证统一为 `aead_dbl_128` 的性能影响（字节循环 vs 64 位）。

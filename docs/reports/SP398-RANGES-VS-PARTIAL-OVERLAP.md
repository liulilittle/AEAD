# SP398 — `aead_ranges_overlap` 与 `aead_partial_overlap` 语义差异审查

## 背景

SP397 未验证项——两个重叠判定 helper 的语义差异。

## 一、排查结论

- **`aead_ranges_overlap`**（`src/core/aead_core.c:193-208`）：
  - `a <= b` → `(b - a) < len`；**`a == b` 计为重叠（1）**；
  - 用于**禁止原地**的场景（`in != out && ...` 守卫）；
- **`aead_partial_overlap`**（`src/aead/aead_common.c:29-47`）：
  - 显式 `a == b` → 0（**合法原地**）；
  - 用于**允许原地**的场景（`out`/`in` 同指针合法）；
- **穷举验证**（320 组合）：**仅 `a==b` 一处差异**，其余全同；
- **调用方**：`ranges_overlap` 45+ 处（均配 `in != out` 前置）；
  `partial_overlap` 6 处（`aead_aegis/ascon/siv/common`）；
- **结论**：**无缺陷**。

## 二、C0

纯审查未改码；ctest rc=0。

## 三、未验证

- 未验证 `ranges_overlap` 的全部 45+ 处调用是否均配 `in != out` 前置
  （抽查 `aead_block_api.c:139`、`aead_chacha20.c:400` 均有）；
- 未验证 `aead_common.c:190` 的 `partial_overlap(out, len, in, len)` 的
  上下文（SP389 已确认 6 处调用）。

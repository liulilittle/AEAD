# SP356 — `aead_ctx_kind_of`/`aead_ctx_state` 非法输入与测试覆盖审查

## 背景

SP355 未验证项——审查 `aead_ctx_kind_of`/`aead_ctx_state` 的非法输入处理。

## 一、排查结论

- **实现**（`aead_core.c:385-419`）：
  - `aead_hdr_sane`：magic + ABI + kind + state **四重检查**；
  - `aead_ctx_kind_of`：非法 → `AEAD_CTX_KIND_FREE`；
  - `aead_ctx_state`：非法 → `AEAD_STATE_FREE`。
- **调用点**：
  - `aead_ctx_kind_of`：`aead.hpp`（7 处）+ `aead_key_sane`（`aead_core.c:428`）；
  - `aead_ctx_state`：**无调用方**（仅声明 + 定义）→ **死代码**。
- **测试覆盖**：
  - `aead_ctx_kind_of`：**无直接测试**（仅 C++ wrapper 间接使用）；
  - `aead_ctx_state`：**无测试**（死代码）。
- **结论**：**无代码缺陷**（非法输入处理正确）；`aead_ctx_state` 为死代码
  （须用户决策）。

## 二、C0

构建零错误零警告；ctest rc=0。

## 三、未验证

- 未验证 `aead.hpp` 的 7 处 `aead_ctx_kind_of` 是否覆盖非法输入；
- 未验证 `aead_hdr_sane` 的 magic 计算（`AEAD_HDR_MAGIC_BASE ^ kind`）。

# tests/arm 恢复测试说明（2026-11-14）

## 背景

`tests/arm/cmakelists.txt.recovered`（历史快照）注册了两个当前树缺失的测试：
`arm_xts`（SP157）与 `arm_sve2_chacha20`。本轮从 opencode.db 恢复其源文件。

## 恢复文件

| 文件 | 状态 | 是否注册 CMakeLists |
| --- | --- | --- |
| `test_arm_xts.c` | **stub**（`AEAD_CHECK(1)`，无验证内容） | 否 |
| `test_arm_sve2_chacha20.c` | 完整（360 行，8 分片 0 冲突重建） | 否 |

## 为什么不注册

### test_arm_xts.c
- 内容仅 `#include "runner.h"` + `AEAD_TEST(arm_xts) { AEAD_CHECK(1); }`——
  **恒真 stub**，注册后只证明「能编译」，无验证价值。
- 当前树 `aead_xts_ce_bulk`（`src/arm/xts_ce.c`）**已接入分发**（`src/arm/aes_ce.c:510`），
  但**无真实测试**——这是**真实缺口**（SP157 同类「compiled-but-never-tested」），
  需按契约重写（非 stub）。

### test_arm_sve2_chacha20.c
- 引用的 `aead_chacha20_xor_arm()` 在当前树**已移除**（当前 `aead_arm_internal.h:68`
  只有 `aead_chacha20_xor_neon`；`_arm` 仅存在于 `.recovered` 快照）。
- 内核 `aead_arm_sve2_chacha20()`（`src/arm/sve2_kernels.c:34/128`）**仍在**，
  但无分发入口 → 属「compiled-but-never-selected」。
- 直接注册会**编译失败**（undeclared identifier）。

## 真实缺口（待办）

1. **XTS 内核无真实测试**：`aead_xts_ce_bulk` 需按 `aead_xts_bulk_fn` 契约补测试
   （KAT + 与 soft 差分 + 边界）。
2. **SVE2 ChaCha20 内核无分发入口**：需决策「接入分发」或「明确不接」（同 SP90
   对 SVE2 SHA-256 的定案），若接入则补测试。

## 使用

- 两文件仅作**防丢档案**，不参与构建。
- 如需启用，须先解决上述符号/契约问题并重新验证。

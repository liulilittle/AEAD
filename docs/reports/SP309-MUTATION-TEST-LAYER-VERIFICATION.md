# SP309 — 改进变异测试（ctest 层验证）

## 背景

SP308 的变异体被**编译门**拦截（`-Werror`，未使用 `v`），未验证 ctest 层
的红。本轮改进变异体使其可编译，验证 **ctest 层的红**。

## 一、改进

- **SP308 变异体**：`return 0u;` → `v` 未使用 → 编译门拦截（KILLED，但非
  ctest 层）；
- **SP309 变异体**：`(void)v; return 0u;` → `v` 保留使用 → 可编译 → ctest
  层验证。

## 二、结果

| 变异 | 被测实现 | 结果 |
|---|---|---|
| A：`aead_ct_is_zero_u32` 返回 0（`(void)v;` 保留） | `src/core/aead_internal.h:30` | **KILLED at test layer**（ctest rc=8） |
| 还原后 | — | 124/124 全过 |

## 三、C0

构建零错误零警告；17 个门禁全部 PASS。

## 四、未验证

- 未验证 `aead_ct_is_zero_u32` 的**等价变异**（如 `>> 31` → `>> 30`）是否
  也被 ctest 拦截；
- 未验证其他关键判定（如 `aead_ct_eq_u8`）的变异是否被 ctest 拦截。

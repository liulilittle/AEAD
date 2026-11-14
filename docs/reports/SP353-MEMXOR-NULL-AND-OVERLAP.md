# SP353 — `aead_memxor` 的 NULL 处理与重叠契约审查

## 背景

SP352 同族——审查 `aead_memxor` 的 NULL 处理与边界。

## 一、排查结论

- **实现**（`src/core/aead_core.c:177-187`）：
  - `dst == NULL || src == NULL` → 返回（**先于循环**，`:181-183`）；
  - 循环 `dst[i] ^= src[i]`（**前向**）。
- **重叠契约**（`include/aead/aead_common.h:435`）：**`dst` 与 `src` 不得重叠**
  （调用方责任）；前向循环在 `src` 落后于 `dst` 时会损坏（**未定义行为**，
  由契约排除）。
- **测试覆盖**（`tests/soft/test_core_utils.c:248-275`）：
  - 正常、`dst == src`（产生零）、NULL+0/NULL+>0；
- **运行验证**：`ctest -R soft_core` **PASS**（0.01 s）。
- **结论**：**无缺陷**。

## 二、C0

构建零错误零警告；ctest rc=0。

## 三、未验证

- 未验证调用方是否**全部**遵守不重叠契约（需扫描 `aead_memxor` 调用点）；
- 未验证 `aead_memxor` 在 `len == 0` 且非 NULL 时的行为（no-op，正确）。

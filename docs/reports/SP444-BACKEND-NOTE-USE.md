# SP444 — `aead_backend_note_use` 计数语义与 hooks 审查

## 背景

SP443 候选——backend 使用计数与测试钩子。

## 一、排查结论

- **`aead_backend_note_use`**（`src/core/aead_backend_hooks.c`）：
  - 越界 id（≥ COUNT）→ AUTO 槽（索引 0）；
  - GNU: `__atomic_add_fetch(..., __ATOMIC_RELAXED)`；
  - MSVC: `_InterlockedIncrement64`；
  - plain: `g_use_counts[id]++`；
  - `AEAD_ENABLE_TEST_HOOKS` 未定义时 `(void)backend`（无开销）；
- **`g_use_counts`**：`uint64_t[AEAD_BACKEND_COUNT]`（13 槽）；
- **`aead_backend_use_counts`**：返回 `g_use_counts` 指针；
- **poison 钩子**：`force_poison` 需 `AEAD_ENABLE_TEST_HOOKS`；
  `poison_armed`/`poison_disarm` 无条件定义；
- **契约**：hooks 符号无条件定义（ABI），行为 opt-in；
- **结论**：**无缺陷**。

## 二、C0

纯审查未改码；ctest rc=0。

## 三、未验证

- 未验证 MSVC `_InterlockedIncrement64` 路径（本环境 GNU）；
- 未验证 `__ATOMIC_RELAXED` 的并发可见性（仅计数，无同步需求）；
- 未验证 poison 钩子的端到端行为（需 `AEAD_ENABLE_TEST_HOOKS` 构建）。

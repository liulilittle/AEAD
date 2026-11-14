# SP365 — `aead_backend_resolve` 决策表穷举审查

## 背景

SP364 同族——审查 `aead_backend_resolve`（`src/core/aead_dispatch.c:635-710`）
的分支优先级与不变式（永不 latch AUTO、错误路径不写 out、poison/env 优先）。

## 一、排查结论

- **分支优先级**（实现 `:641-709`）：
  1. `out == NULL` → `NULL_PTR`；
  2. `aead_cpu_init` 失败 → `INTERNAL`；
  3. poison 武装 → latch `AEAD_POISON_BACKEND_ID`（`OK`）；
  4. env 错误 → `BACKEND_UNAVAILABLE`；
  5. `requested` 具体：未编译 → `NOT_SUPPORTED`；不可用 →
     `BACKEND_UNAVAILABLE`；force 冲突 → `BACKEND_UNAVAILABLE`；否则 latch；
  6. `requested == AUTO`：force 非空走 5 同检查；否则 `best`（AUTO→SOFT、
     未编译→SOFT）；
- **决策表穷举**（`sp365_scan1.py`）：576 组合（requested×forced×compiled×
  available×poison×env）**0 违规**：
  - `OK` 时 out 永不为 AUTO/POISON（除非 poison 武装）；
  - `OK` 时 out 必在 compiled ∩ available 中；
  - 错误路径 out 恒为 NULL；
- **测试覆盖**（`tests/soft/test_core_utils.c:33-62`）：
  - `core_reports_backend`：resolve(AUTO) 报告通道 + force=soft 时 latch soft
    + 拒绝时 out 保持 AUTO；
- **结论**：**无缺陷**。

## 二、C0

纯审查未改码；ctest rc=0。

## 三、未验证

- 未验证 `aead_backend_announce` 的报告通道在 shipped 构建下被
  `AEAD_BACKEND_REPORT` 正确消解（宏展开为 `((void)0)`）；
- 未验证 poison 路径在真实测试钩子下的端到端行为（需 `AEAD_ENABLE_TEST_HOOKS`）。

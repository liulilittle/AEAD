# SP423 — `aead_init` 的 CAS 状态机完整性审查

## 背景

SP422 候选——`aead_init` 的状态机。

## 一、排查结论

- **状态常量**（`src/core/aead_init.c`）：
  `UNINIT=0`、`BUSY=1`、`OK=2`、`FAIL=3`；初始 `UNINIT`；
- **状态机**：
  1. 读 `state`：`OK` → 直接返回；`FAIL` → `ERR_INTERNAL`；
  2. `CAS(UNINIT→BUSY)` 成功者：`cpu_init` → `best` →
     `selftest(best)`；`NOT_SUPPORTED` 则回退 `selftest(SOFT)`；
     失败 → `store(FAIL)`；成功 → `store(OK)`；
  3. CAS 失败者：等待循环（仅等 `BUSY`）→ 读终态返回；
- **转换完整性**：
  - `UNINIT → BUSY`（`:51` CAS）；
  - `BUSY → OK`（`:67` store）；
  - `BUSY → FAIL`（`:64` store）；
  - 等待者读 `OK/FAIL`（`:76-77`）；
- **结论**：**无缺陷**。

## 二、C0

纯审查未改码；ctest rc=0。

## 三、未验证

- 未验证 `FAIL` 状态是否可恢复（一旦 FAIL 则永久 `ERR_INTERNAL`，
  无重试路径——设计如此）；
- 未验证等待循环在 `FAIL` 提前返回时的行为（`BUSY` 不可能是 FAIL）。

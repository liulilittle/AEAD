# SP415 — `aead_backend_best`/`pick_best` 选型顺序审查

## 背景

SP414 候选——后端选型顺序。

## 一、排查结论

- **`aead_backend_best`**（`src/core/aead_cpu.c`）：
  - `cpu_init != OK` → SOFT；否则返回 `g_cpu_best`（原子加载）；
- **`g_cpu_best` 写入**（`:814-817`）：`cpu_init` 的 CAS 单次路径中
  `pick_best(features)` → 原子存储；
- **`aead_cpu_pick_best`**（`src/core/aead_cpu.c`）：
  - 顺序表 12 项（非 AUTO 后端全覆盖、无遗漏/重复、SOFT 末位）；
  - 逐个 `cpu_supports && has_table` 检查，返回首个匹配；
  - 无匹配 → SOFT；
- **验证**：12/12 对应（前缀修正后 0 遗漏/0 多余/0 重复）；
- **结论**：**无缺陷**。

## 二、C0

纯审查未改码；ctest rc=0。

## 三、未验证

- 未验证 `g_cpu_best` 的初始化值（`cpu_init` 前为 0=AUTO，`best()`
  在 init 失败时返回 SOFT）；
- 未验证 `aead_atomic_cas_u32` 的并发语义（SP367 已确认）。

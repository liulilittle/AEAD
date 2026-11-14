# SP446 — `aead_init` CAS 状态机与 `aead_selftest_all` 调度审查

## 背景

SP445 候选——init/selftest 域。

## 一、排查结论

- **`aead_init`**（`src/core/aead_init.c`）：
  - 状态机 4 态：UNINIT/BUSY/OK/FAIL；
  - OK → 立即返回；FAIL → `ERR_INTERNAL`；
  - CAS UNINIT→BUSY；成功者执行 `cpu_init` + `backend_selftest(best)`；
  - `NOT_SUPPORTED` → 回退 `selftest(SOFT)`；
  - 失败 → `FAIL`；成功 → `OK`；
  - BUSY（其他线程）→ 自旋读状态 → OK/FAIL；
- **`aead_selftest_all`**（`src/core/aead_init.c`）：
  - 12 后端遍历（SOFT + 11 硬件）；
  - 跳过未编译/不可用；任一失败 → `ERR_INTERNAL`；
  - `ran` 守卫（SOFT 恒在，故恒为 1）；
- **集合对齐**：selftest_all 12 项 == pick_best 12 项（0 缺失 0 多余，
  顺序不同但集合一致）；
- **结论**：**无缺陷**。

## 二、C0

纯审查未改码；ctest rc=0。

## 三、未验证

- 未验证 `aead_init` 的 BUSY 自旋在极端情况下的收敛性；
- 未验证 `aead_backend_selftest(best)` 的 best 与 selftest_all 的
  顺序差异是否影响测试覆盖；
- 未验证 `AEAD_INIT_FAIL` 后的恢复路径（是否可重试）。

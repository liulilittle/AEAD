# SP420 — `aead_backend_announce` 副作用与 `aead_cpu_init` CAS 并发审查

## 背景

SP419 候选——announce 副作用与 init 并发。

## 一、排查结论

- **`aead_backend_announce`**（`src/core/aead_dispatch.c`）：
  - 副作用仅 `AEAD_BACKEND_REPORT(aead_backend_name(backend))`；
  - 发布构建中宏为 `((void)0)`（no-op），`(void)backend` 防
    `-Werror` 未用参数；
  - 调用方 6 处（`cpu_init:835,837` + `resolve:660,684,696,708`）；
- **`aead_cpu_init` CAS 语义**（`:804-849`）：
  1. `READY` → 直接返回；
  2. `CAS(UNINIT→BUSY)` 成功者执行 detect/pick/env/store；
  3. 失败者进入**有界 yield 循环**等待 `READY`（无锁、无自旋计数）；
  4. 状态机在 `READY` 前发布 `features/best/env`（release 语义）；
- **并发正确性**：CAS 保证单次初始化；等待者读到 `READY` 时所有
  store 已发布（原子序）；
- **结论**：**无缺陷**。

## 二、C0

纯审查未改码；ctest rc=0。

## 三、未验证

- 未验证 `AEAD_BACKEND_REPORT` 在测试构建的展开（tests/harness）；
- 未验证等待循环在极端调度下的活性（无超时，依赖检测线程完成）。

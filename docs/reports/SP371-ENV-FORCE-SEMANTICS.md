# SP371 — env 强制语义审查（apply_env / env_status / FORCE_BAD）

## 背景

SP370 同族——审查 `aead_cpu_apply_env`（`src/core/aead_cpu.c:743-773`）的
env 解析结果、`aead_cpu_env_status`（`:966-972`）的语义，与
`aead_backend_resolve` 的 env 拒绝路径一致性。

## 一、排查结论

- **apply_env 五类结果**（`:743-767`）：
  1. `name == NULL/空` → 直接 return（`g_forced`/`g_env_status` 不变）；
  2. 解析失败 → `g_forced = AEAD_FORCE_BAD` + `g_env_status = BACKEND_UNAVAILABLE`；
  3. `backend == AUTO` → 直接 return；
  4. 不支持/未编译 → `g_forced = AEAD_FORCE_BAD` + `g_env_status = BACKEND_UNAVAILABLE`；
  5. 成功 → `g_forced = backend`；
- **`AEAD_FORCE_BAD = 0x7F`**；`aead_cpu_forced_get` 把 `FORCE_BAD` 映射为
  `AUTO`（不 latch 坏值）；
- **`aead_cpu_env_status`**（`:966-972`）：先 `aead_cpu_init`，返回
  `g_env_status`；
- **`aead_backend_resolve`**（`src/core/aead_dispatch.c:664-669`）：
  `env_st != OK` → `BACKEND_UNAVAILABLE`，且 env 检查在 requested 分支
  **之前**（优先级正确）；
- **一致性**：env 失败时 `g_forced = FORCE_BAD`（→`AUTO`）且
  `env_status != OK`（→resolve 拒绝），两者一致；
- **测试覆盖**：`AEAD_FORCE_BACKEND` 通过 harness 间接覆盖
  （`tests/arm/test_arm_backend.c:518-851`、`tests/api/test_xts_backend_parity.c:108`）；
- **结论**：**无缺陷**。

## 二、C0

纯审查未改码；ctest rc=0。

## 三、未验证

- 未验证 `AEAD_CPU_READ_ENV` 构建配置下的端到端 env 行为（需 test 构建）；
- 未验证 `g_env_status` 的初始值（应为 `AEAD_OK`）。

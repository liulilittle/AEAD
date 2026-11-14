# SP436 — `aead_backend_resolve` env 交互完整性审查

## 背景

SP435 候选——后端解析与 env 交互。

## 一、排查结论

- **`aead_backend_resolve`**（`src/core/aead_dispatch.c`）：
  - NULL 检查 + `aead_cpu_init` 失败 → `ERR_INTERNAL`；
  - poison hook 优先（测试钩子）；
  - env 失败 → `ERR_BACKEND_UNAVAILABLE`（不静默回退）；
  - requested != AUTO：compiled → available → forced 冲突检查；
  - requested == AUTO：forced 优先 → best → SOFT 兜底；
  - 每条成功路径 `aead_backend_announce`；
- **`aead_cpu_apply_env`**（`src/core/aead_cpu.c`）：
  - `AEAD_FORCE_BACKEND` 解析失败 → `FORCE_BAD` + `env_status`；
  - AUTO 不强制；
  - 不支持/无表 → `FORCE_BAD`；
- **`aead_parse_backend`**（`src/core/aead_cpu.c`）：26 行表覆盖
  13 后端（0 缺失 0 多余）；别名全部与 `aead_backend_name` 一致；
- **`aead_backend_name`**（`src/core/aead_core.c`）：13 cases + default
  "unknown"；
- **`aead_backend_selftest`**（`src/core/aead_core.c`）：SOFT →
  `aead_soft_selftest`；AUTO → `ERR_INVALID_ARG`；NEON/x86/SP4 各
  架构守卫 + available 检查；default → `ERR_NOT_SUPPORTED`；
- **结论**：**无缺陷**。

## 二、C0

纯审查未改码；ctest rc=0。

## 三、未验证

- 未验证 `aead_backend_poison_armed` 的钩子语义（需 `AEAD_ENABLE_TEST_HOOKS`）；
- 未验证 `aead_backend_compiled` 与 `aead_backend_has_table` 的等价性；
- 未验证 `aead_cpu_env_status` 的内存序（SP423 已覆盖 CAS 状态机）。

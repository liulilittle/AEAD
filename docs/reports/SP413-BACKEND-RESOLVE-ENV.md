# SP413 — `aead_backend_resolve` 的 env 交互完整性审查

## 背景

SP412 候选——`resolve` 与 env 的优先级链。

## 一、排查结论

- **`aead_backend_resolve`**（`src/core/aead_dispatch.c`）优先级链：
  1. `out == NULL` → `ERR_NULL_PTR`；
  2. `cpu_init != OK` → `ERR_INTERNAL`；
  3. `poison_armed` → `POISON (0xFF)`；
  4. `env_status != OK` → `ERR_BACKEND_UNAVAILABLE`；
  5. `requested != AUTO`：compiled/available 检查 + forced 一致性；
  6. `forced != AUTO`：compiled/available 检查；
  7. `best()` → AUTO 则 SOFT；!compiled 则 SOFT；
- **`aead_cpu_apply_env`**（`src/core/aead_cpu.c`）：解析
  `AEAD_FORCE_BACKEND`；`AUTO` 不强制；不支持则 `FORCE_BAD` +
  `env_status=BACKEND_UNAVAILABLE`；
- **14/14 向量正确**（Python 模型）：覆盖 NULL/cpu_init/poison/env/
  requested 3 检查/forced 一致性/AUTO→forced/best→SOFT；
- **结论**：**无缺陷**。

## 二、C0

纯审查未改码；ctest rc=0。

## 三、未验证

- 未验证 `aead_backend_forced` 的 env 缓存语义（SP371 已确认）；
- 未验证 `aead_backend_announce` 的副作用（日志/计数）。

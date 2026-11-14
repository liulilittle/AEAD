# SP419 — `aead_cpu_features`/`aead_backend_use_counts` 访问器契约审查

## 背景

SP418 候选——访问器契约。

## 一、排查结论

- **`aead_cpu_features`**（`src/core/aead_cpu.c`）：
  - `cpu_init != OK` → 0；否则原子加载 `g_cpu_features`；
- **`aead_backend_use_counts`**（`src/core/aead_backend_hooks.c`）：
  - 直接返回 `g_use_counts`（`AEAD_BACKEND_COUNT` 项）；
- **`aead_cpu_env_status`**（`src/core/aead_cpu.c`）：
  - `cpu_init != OK` → `ERR_INTERNAL`；否则原子加载 `g_env_status`；
- **`aead_backend_forced`**（`src/core/aead_core.c`）：委托
  `aead_cpu_forced_get`；
- **`aead_cpu_forced_get`**：`cpu_init != OK` → AUTO；原子加载
  `g_forced`；`FORCE_BAD` → AUTO；
- **一致性**：所有访问器先 `cpu_init` 再原子加载（除 `use_counts`
  为纯表读取）；
- **结论**：**无缺陷**。

## 二、C0

纯审查未改码；ctest rc=0。

## 三、未验证

- 未验证 `g_use_counts` 的并发读取安全性（RELAXED 递增，读取无同步）；
- 未验证 `use_counts` 返回指针的生命周期（静态表，永久有效）。

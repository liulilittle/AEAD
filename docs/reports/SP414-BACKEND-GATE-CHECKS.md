# SP414 — `aead_backend_available`/`compiled`/`has_table` 架构门控审查

## 背景

SP413 候选——后端可用性/编译/表存在性门控。

## 一、排查结论

- **`aead_backend_available`**（`src/core/aead_cpu.c`）：
  - `AUTO` → 0；`SOFT` → 1；其他 → `cpu_supports(features, backend)`；
- **`aead_backend_compiled`**（`src/core/aead_cpu.c`）：
  - 直接委托 `aead_backend_has_table`；
- **`aead_backend_has_table`**（`src/core/aead_dispatch.c:598-606`）：
  - `id >= AEAD_BACKEND_TABLE_LEN` → 0；否则 `g_backend_tables[id] != NULL`；
- **尺寸一致性**：`AEAD_BACKEND_TABLE_LEN = ((size_t)AEAD_BACKEND_COUNT)`
  （`aead_dispatch.c:572`）——表长 == 枚举数；
- **结论**：**无缺陷**。

## 二、C0

纯审查未改码；ctest rc=0。

## 三、未验证

- 未验证 `g_backend_tables` 各槽位的 NULL/非 NULL 分布（SP364 已确认
  表对齐）；
- 未验证 `aead_cpu_supports` 的位映射（SP368 已确认）。

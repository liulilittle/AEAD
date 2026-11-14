# SP437 — `aead_backend_compiled`/`aead_ops_for`/`g_backend_tables` 等价性与越界审查

## 背景

SP436 候选——后端编译/表/越界路径。

## 一、排查结论

- **`aead_backend_compiled`**（`src/core/aead_cpu.c`）≡
  `aead_backend_has_table`（同函数体，4 行）；
- **`aead_ops_for`**（`src/core/aead_dispatch.c`）：
  - `id >= TABLE_LEN || g_backend_tables[id] == NULL` → `&aead_soft_ops`；
  - 否则 `g_backend_tables[id]`；
  - 注释明确 AUTO 也映射 SOFT（非 NULL 兜底）；
- **`g_backend_tables`**（`src/core/aead_dispatch.c`）：
  - `AEAD_BACKEND_TABLE_LEN = AEAD_BACKEND_COUNT = 13`；
  - 13 槽：AUTO→SOFT, SOFT→SOFT, AESNI/AVX2/VAES/AVX512/GFNI（x86 分支
    或 5 NULL）, NEON, RISCV64, PPC64LE, S390X, MIPS64, LOONGARCH；
  - 两架构分支（x86_64 / 非 x86_64）各 13 项，**0 超量 0 不足**；
- **`aead_backend_poison_armed`**（`src/core/aead_backend_hooks.c`）：
  - `g_poison_armed != 0`；`force_poison` 需 `AEAD_ENABLE_TEST_HOOKS`；
- **`AEAD_POISON_BACKEND_ID = 0xFFu`**（`src/core/aead_api_internal.h`）>
  COUNT=13 → `aead_ops_for` 越界返回 SOFT（不调用 NULL）；
- **`AEAD_FORCE_BAD = 0x7Fu`**（`src/core/aead_cpu.c`）哨兵；
- **结论**：**无缺陷**。

## 二、C0

纯审查未改码；ctest rc=0。

## 三、未验证

- 未验证 `AEAD_NEON_TABLE`/`AEAD_RISCV64_TABLE` 等宏在交叉构建下的展开；
- 未验证 `aead_backend_poison_armed` 的并发语义（测试钩子，单线程）；
- 未验证 `aead_ops_for` 的 poison id 路径（`0xFF` 越界 → SOFT，由
  `aead_backend_resolve` 注入）。

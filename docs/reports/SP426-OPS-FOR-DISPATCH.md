# SP426 — `aead_ops_for` 分派逻辑审查

## 背景

SP425 候选——`aead_ops_for` 的分派与 NULL 回退。

## 一、排查结论

- **`aead_ops_for`**（`src/core/aead_dispatch.c:608-619`）：
  - `id >= TABLE_LEN` 或 `g_backend_tables[id] == NULL` →
    `&aead_soft_ops`（never NULL）；
  - 否则返回表项；
- **`g_backend_tables`**（`:574-596`）：**指针数组** 14 槽
  （AUTO + 13 后端）；
  - AUTO/SOFT → `&aead_soft_ops`（永不 NULL）；
  - x86-64 下 AESNI/AVX2/VAES/AVX512/GFNI → 各自 ops；
    非 x86-64 → NULL；
  - NEON/RISCV64/PPC64LE/S390X/MIPS64/LOONGARCH → 条件宏
    （`AEAD_*_TABLE`）；
- **`aead_soft_ops`**（`:540-`）：`AEAD_SOFT_OPS_INIT` 初始化；
- **契约**（`aead_internal.h:634`）："never NULL; always returns a
  usable table"——符合；
- **调用方**：38 处（block/key/mac/gcm/ccp/dispatch）；
- **结论**：**无缺陷**。

## 二、C0

纯审查未改码；ctest rc=0。

## 三、未验证

- 未验证 `AEAD_*_TABLE` 宏在非对应架构下的值（应为 NULL）；
- 未验证 `AEAD_SOFT_OPS_INIT` 覆盖全部 24 槽。

# SP403 — `aead_backend_name` 的枚举覆盖审查

## 背景

SP402 候选——`aead_backend_name` 的枚举-开关对应与 default。

## 一、排查结论

- **定义**（`src/core/aead_core.c`）：
  - 13 cases（`AUTO/SOFT/AESNI/AVX2/VAES/AVX512/GFNI/NEON/RISCV64/
    PPC64LE/S390X/MIPS64/LOONGARCH`）+ default → `"unknown"`；
- **枚举**（`include/aead/aead_common.h:254-273`）：
  `AUTO=0..LOONGARCH=12, COUNT=13`——**13 值，switch 全覆盖**
  （`COUNT` 走 default → `"unknown"`）；
- **契约**：default → `"unknown"`（never NULL）；
- **结论**：**无缺陷**。

## 二、C0

纯审查未改码；ctest rc=0。

## 三、未验证

- 未验证 `COUNT` 哨兵走 default 的头文件契约；
- 未验证测试对 `"unknown"` 的断言（SP362 已确认往返一致性）。

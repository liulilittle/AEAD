# SP364 — backend 表索引对齐与 GHASH 槽位审查

## 背景

SP363 同族——审查 `g_backend_tables`（`src/core/aead_dispatch.c:574-596`）
索引与 `aead_backend` 枚举的对齐，以及各 ops 表的 GHASH 槽位。

## 一、排查结论

- **表索引对齐**：`g_backend_tables` x86-64 分支 **13 项**，与枚举 13 个
  backend（AUTO..LOONGARCH）**逐项对齐**：
  - `[0]`/`[1]` = `&aead_soft_ops`（AUTO 永不 latch，SOFT 常驻）；
  - `[2..6]` = `aesni`/`avx2`/`vaes`/`avx512`/`gfni`；
  - `[7..12]` = `AEAD_*_TABLE` 宏（NEON/RISCV64/PPC64LE/S390X/MIPS64/LOONGARCH）；
- **GHASH 槽位**（`src/x86/x86_ops.c` shipped 分支，5 个 x86 表）：
  - `aesni`/`avx2`/`vaes` → `aead_ghash_pclmul`；
  - `avx512`/`gfni` → `aead_ghash_vpclmul`；
  - **全部非 NULL**（与 `aead_backend_provides_ghash` 一致）；
- **`aead_backend_provides_ghash`**（`src/core/aead_cpu.c:897-921`）：
  AUTO/SOFT→0、无表→0、s390x 特殊（问硬件谓词）、其余查 `ops->ghash`；
- **测试覆盖**：`tests/aead/test_aead_gcm_siv.c:802`、
  `tests/api/test_api_core.c:243-455`；
- **结论**：**无缺陷**。

## 二、C0

纯审查未改码；ctest rc=0。

## 三、未验证

- 未验证非 x86 架构（ARM/RISC-V/PPC/s390x/MIPS/LoongArch）的 GHASH 槽位
  （需交叉构建）；
- 未验证 `aead_backend_provides_ghash` 的 s390x 特殊路径（需 s390x 硬件）。

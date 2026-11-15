# 交付缺口补遗：digest 档层回归（2026-11-15，轮 460）

> 依据：事故前 `delivery.md`（db 恢复，`.opencode/recovered/files/build/delivery.md`）、
> 事故前树快照（`.opencode/recovered/files/src/`）、opencode.db 恢复库（只读
> `mode=ro&immutable=1`）、当前树代码证据。

## 一、结论

当前树 `src/soft/digest_api.c` 的 digest 实现档（`AEAD_DIGEST_IMPL_*`）只有 **6 档**，
事故前树有 **11 档**。缺失 5 档，其中 **MD5_AVX2 是交付明确声明「已接线」的功能**。

| 档 | 事故前 | 当前树 | 证据 |
| --- | --- | --- | --- |
| `AEAD_DIGEST_IMPL_MD5_AVX2` (7) | **auto 选定** | 缺失 | `delivery.md:240`「MD5 AVX2 已接线（1.05–1.13x）」；事故前 `digest_api.c:453-454` best_impl 选定、`:1510-1514` bulk 分派 `aead_md5_blocks_stream_avx2`；`aead_digest_internal.h:141-151` 声明「IS auto-selected」 |
| `AEAD_DIGEST_IMPL_BLAKE2_AVX2` (6) | 刻意不进 auto（慢 11.3–18.0%） | 缺失 | `delivery.md:221/242` 缺口 #8；事故前 `digest_api.c:180-186`、`:640-643`（"avx2" 别名可达） |
| `AEAD_DIGEST_IMPL_PPC_SHA` (8) | 不进 auto（四倍功） | 缺失 | 事故前 `digest_api.c:1415-1430`（SHA-256 bulk 分派） |
| `AEAD_DIGEST_IMPL_S390X_KIMD` (9) | auto 选定 | 缺失 | 事故前 `digest_api.c:1382-1385`（SHA-512）、`:1431-1435`（SHA-256） |
| `AEAD_DIGEST_IMPL_RISCV_ZKN` (10) | auto 选定 | 缺失 | 事故前 `digest_api.c:1387-1399`（SHA-512）、`:1437-1452`（SHA-256） |

当前树证据（[BASH:grep]）：

```
live MD5_AVX2 refs: 0 | BLAKE2_AVX2: 0
live aead_md5_blocks_stream_avx2: 0
live hdr IMPL_MD5_AVX2: False | IMPL_BLAKE2_AVX2: False
live ids: ['ARMCE','AVX2','AVX512','BMI','SHANI','SOFT']
missing in live: ['BLAKE2_AVX2','MD5_AVX2','PPC_SHA','RISCV_ZKN','S390X_KIMD']
```

当前树 MD5 bulk 路径（`src/soft/digest_api.c:1013-1026`）为 `(void)impl;` + 便携内核，
即**任何后端都不接管 MD5**。

## 二、内核源码可得性（opencode.db 只读检索）

| 档 | 内核源码 | 可得性 |
| --- | --- | --- |
| MD5_AVX2 | `src/x86/md5_avx2.c` 的 `aead_md5_blocks_stream_avx2` | **部分**：db 有该文件 1-61/96-179/196-206 行读记录，缺 62-95、180-195（`blocks_stream` 本体所在区间）；当前树已有 x4 内核（`aead_md5_compress4_bulk`），单流档需按此权威描述重实现 |
| BLAKE2_AVX2 | `src/x86/blake2_avx2.c` | **不可得**：db 0 次文件读；仅 `delivery.md` #8 的实测结论（慢于标量，刻意不启用） |
| PPC_SHA | `src/sp4/ppc64le_sha.c` | **不可得**：db 0 次文件读；事故前快照无此文件 |
| S390X_KIMD | `src/sp4/s390x_cpacf.c` | **部分**：事故前快照有该文件（含 `s390x_kimd`/`s390x_kma` 内联汇编），db 有 380-419 行读记录；缺对外 `aead_s390x_sha256_blocks`/`sha512_blocks` 封装 |
| RISCV_ZKN | `src/sp4/riscv64_zkn.c` | **不可得**：db 0 次文件读 |

## 三、处置计划

1. **MD5_AVX2**：✅ 已完成（6d209b7）。按事故前权威描述（寄存器保持 + 折叠内存操作数，
   轮次仍标量）重建 `aead_md5_blocks_stream_avx2`，补 `AEAD_DIGEST_IMPL_MD5_AVX2` 档
   + auto 选定 + `md5-avx2`/`avx2` 别名 + 测试。native 70/70、aarch64 66/66；
   变异（轮常数 / 块间重载）RED→GREEN byte-identical。
2. **BLAKE2_AVX2**：❌ 不实现。无源码且交付权威判定其慢于标量——恢复它等于引入已知
   性能回退。记为「不可恢复（无源码）+ 交付判定为刻意不启用」。
3. **S390X_KIMD**：❌ 不接线。事故前快照有 `src/sp4/s390x_cpacf.c` 的 `s390x_kimd`
   内联汇编，但缺对外 `aead_s390x_sha{,512}_blocks` 封装与 `aead_s390x_kimd_available`
   gate（db 0 命中）；当前树 `src/sp4/aead_sp4_internal.h:43-44` 明确「no KVX/KDSA
   kernel published」为刻意设计。造一个只有内联汇编、无封装的档会得到不可验证的
   悬挂档，故不实施。
4. **PPC_SHA / RISCV_ZKN**：❌ 不可恢复（`ppc64le_sha.c`/`riscv64_zkn.c` 全盘无副本）。
5. 全量回归 + 缺口表更新 + W8。✅（native 70/70、aarch64 66/66）

## 四、诚实边界

- 本轮**未改动任何产品代码**（仅审计 + 备份），C0 不适用于代码改动。
- 事故前 `md5_avx2.c` 的 62-95/180-195 行不在 db 中，重实现属**按权威描述重建**，
  非逐字恢复，须以 RFC 1321 + 便携内核等价性为准验证。
- s390x/PPC/RISC-V 档在本机（x86_64 + qemu）不可执行验证。

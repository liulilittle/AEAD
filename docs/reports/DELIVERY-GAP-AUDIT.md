# 交付缺口清点（2026-11-15，轮 446）

> 依据：事故前交付权威 `delivery.md`（db 恢复，`.opencode/recovered/files/build/delivery.md`）
> §7 完整缺口清单 + 当前树核实（`src/`、`include/`、CMake）。

## 一、当前树核实（代码证据）

| 项 | 当前树状态 | 证据 |
| --- | --- | --- |
| MD5 | 纯标量（168 行，0 SIMD） | `src/soft/md5_soft.c`（avx/sse/bmi 计数 0） |
| RC4 多流内核 | **已恢复内部批量内核**（`src/x86/rc4_multi_avx2.c`，4 流 AVX2） | `audit_delivery_gaps.py`「33 src/x86/rc4_multi_avx2.c present」= OK |
| MD5 x4/x8 内核 | **已恢复 x4 AVX2 内核**（`src/x86/md5_avx2.c` + `AEAD_DIGEST_IMPL_MD5_AVX2` 档自动选用） | `audit_delivery_gaps.py`「29 src/x86/md5_avx2.c present」「MD5 AVX2 tier auto-selected」= OK |
| SHA3 AVX-512/BMI | **已接线**（auto 选 BMI） | `digest_api.c:216-249`；实测 `pick_impl=bmi` |
| SM4 向量内核（s390x/PPC64LE/MIPS64） | 已接线 | `src/x86/sm4_gfni.c` 等 + `delivery.md` #46 已闭环 |
| SVE2 SHA-256 | 标量实质、不接分发（SP90 定案） | `src/arm/sve2_kernels.c` |

## 二、真实未恢复/未实现缺口（诚实）

| # | 缺口 | 性质 | 依据 |
| --- | --- | --- | --- |
| 29 | MD5 单流无真 ISA 加速 | **已恢复**（2026-11-15 轮 460）：事故前树有 `AEAD_DIGEST_IMPL_MD5_AVX2`(7) 档且 **auto 选定**（`delivery.md:240` 声明 1.05–1.13x）；本轮按权威描述重建内核 `aead_md5_blocks_stream_avx2` + 档接线 + auto/别名，`tests/x86/test_md5_x4.c` 5/5、native 70/70、aarch64 66/66。详见 `DIGEST-TIER-REGRESSION.md` | `delivery.md` #29；6d209b7 |
| 8 | BLAKE2 AVX2 慢于标量 | **不可恢复（无源码）**：`blake2_avx2.c` 在 opencode.db 0 次文件读、全盘无副本；且交付权威判定其慢于标量 11.3–18.0%（BLAKE2b）/2.5–9.8%（BLAKE2s），**刻意不启用**。恢复等于引入已知回退，本轮不实现 | `delivery.md` #8；`DIGEST-TIER-REGRESSION.md` §2 |
| — | digest 档层：`S390X_KIMD` / `PPC_SHA` / `RISCV_ZKN` | **不可恢复（部分源码，无对外封装/gate）**：`src/sp4/s390x_cpacf.c` 仅含 `s390x_kimd`/`s390x_kma` 内联汇编，缺 `aead_s390x_sha{,512}_blocks` 封装与 `aead_s390x_kimd_available` gate（db 0 命中）；`ppc64le_sha.c`/`riscv64_zkn.c` 全盘无副本。当前树 `aead_sp4_internal.h:43-44` 明确「no KVX/KDSA kernel published」为**刻意设计** | `DIGEST-TIER-REGRESSION.md` §2 |
| 33 | `aead_rc4_multi_xor_avx2/_neon` 无调用者 | **已新增内部批量内核**（2026-11-15）：`src/x86/rc4_multi_avx2.c` 4 流并行，测试 `tests/x86/test_rc4_multi.c` 3/3；**单流默认路径仍不接** | `delivery.md` #33；58df8bc |
| 35 | RISC-V SHA-256（Zknh）性能未测 | 环境限制（无真机；指令数 2.04x 已测） | `delivery.md` #35 |
| 4 | s390x AES/GHASH CPACF 动态未验证 | 环境限制（需 z13+ 真机） | `delivery.md` #4 |
| 16 | SVE2 真机负控缺失 | 环境限制（需无 SVE2 AArch64 真机） | `delivery.md` #16 |
| 13 | ARM IDEA/RC2/RC4 无性能 | 环境限制（需 ARM 真机） | `delivery.md` #13 |
| 40 | SM4 四平台仍 portable | **部分未达成**（诚实化后保留） | `delivery.md` #40 |

## 三、R12 与缺口的关系（轮 444/445 结论）

- R12 摘要族慢的根因：**SHA-512 串行链（架构性）** + **SHA3/BLAKE2 未接 SIMD
  （决策/实现）**。SHA3 BMI 已接线生效（轮 445）；AVX-512 单流不如 BMI。
- MD5 慢（0.83x）：串行链无 ISA 加速，属 #29；**多消息内核不存在**，实现它
  属**新增功能**（超出「恢复」范畴）。

## 四、须用户决策（G1）

1. **是否实现 MD5 x4/x8 多消息 AVX2 内核 + 多流 API**（#29/#33）——属新功能，
   非恢复；且需扩已冻结 API（`API_FREEZE.md` 11 头文件/208 函数）。
2. **是否修订 R12 措辞**（轮 444 建议 3）。
3. 其余环境限制项（#4/#13/#16/#35）**维持挂账**。

## 五、诚实边界

- `delivery.md` 为 db 恢复的**事故前**快照（未入库 `docs/`）；本清点以其 §7 为准。
- 本轮**未改动任何代码**（纯清点），C0 不适用。
- 真硅片 R12/TVLA-perf、真机 MTE、MSVC ARM64 仍 G1 结构性未验证（需真硬件/真工具链）。
- 已实测通过（此前误列为环境限制）：ASan+UBSan 88/88（轮 575）、TSan 88/88（轮 582）、MSVC x64（轮 576）。
- 结构性不适用（库内无对应被测面，非"待验证"）：真物理盘掉电（`src/`+`include/` 零 `fsync`/`O_DIRECT`）、多节点 L2-L4（零 `quorum`/`leader`/`consensus` 符号，`raft` 命中全为 `draft` 子串）（轮 583）。

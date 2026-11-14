# plan.md — 任务方案（事故重建骨架）

> 重建说明：见 memory.md 顶部。原 1049 行版本已随 2026-11-11 两次事故丢失，本文件为 2026-11-12 骨架；若用户恢复 VCS/备份全文，须以之为准覆盖。
> `/mnt/f/AEAD/.opencode/backups/plan.md.20261027-192006`
## 冻结需求（R1–R12，事故前已冻结）
- R1 zero-dependency Pure-C99 core；R2 C++ header-only RAII；R3–R6 AES/SM4/ChaCha20/Poly1305/XChaCha20 及 AEAD；R7/R7b 全指令集支持且按实测工具链能力驱动；R8 OpenSSL 差分/KAT；R9 qemu 门控；R10 英文代码注释、双语文档；R11 可复现基准；R12 同机性能须明显超过 OpenSSL。
- R1 Pure-C99 core library, zero external dependencies.
- R2 C++ header-only RAII wrapper over the C API.
- [x] P0–P10：全部完成（SP238 收口 P9，四配置 C0 94/97/96/96、七平台交叉 0/0、六套互操作矩阵 24+16+13+20+8+21+6 全绿）。
- [x] SP237 五项决策：删 `aead_ct_eq_u8`、删 `aead_poison_check`、统一 `aead_key_dbl`→`aead_dbl_128`、对齐 `aead_ranges_overlap`。
- [x] SP239：`plan.md:124` 更正 SLH-DSA SHAKE 族非零 SIMD（经 `aead_pq_sponge`→`aead_pq_keccakf1600` 分发，BMI1 自动 + AVX2/NEON opt-in），标「已处理 — 有意为之，非缺口」。
- [x] SP240：`aead_ranges_overlap` 回归修复（恢复严格语义，含注释与变异红→绿）；`build-deliver` ctest 124/124、`build-deliver-asio` 123/123、`perf-floor-gate.sh` SUMMARY: PASS，fingerprint `d5763e75ed2a787578d1198b731d92a9d6d601130dc166e2f7012c0b05d724f2`。
R4  AEAD: AES-GCM, AES-CCM, AES-EAX, AES-OCB (RFC 7253), AES-SIV (RFC 5297), AES-GCM-SIV (RFC 8452).
R5  SM4 (GB/T 32907): ECB, CBC, CFB, OFB, CTR, XTS + SM4-GCM, SM4-CCM.
R6  ChaCha20 (RFC 8439), Poly1305, ChaCha20-Poly1305, XChaCha20-Poly1305 (draft-irtf-cfrg-xchacha).
R7  CPU acceleration: x86-64 AES-NI, PCLMULQDQ, AVX2, VAES, AVX-512F/VL, GFNI, SHA-NI; AArch64 ARMv8 Crypto Extensions (AESE/AESMC/PMULL/SHA) + NEON.
R7b **HARD (user, 2026-10-20): support every instruction set, for maximum generality.** The
    backend matrix must be driven by *measured toolchain capability*, not by aspiration. Verified
- 缺口：`aead_arm_sve2_sha256_blocks`（`src/arm/sve2_kernels.c:404`）编进 `libaead.a`（`CMakeLists.txt:453` `-march=armv8.2-a+sve2`）但**零产品调用、零测试调用**；`scripts/isa-dead-kernel.py:75-81` 已登记 `KNOWN_DEAD`，SP90/`build/ACCEPTANCE.md:275-281` 定案「实现存在但不接（SVE 仅向量化消息扩展，SHA-CE 是 wired 加速）」——属 compiled-but-never-selected 正确性盲区。
    - x86-64: AES-NI, PCLMULQDQ, AVX2, VAES, VPCLMULQDQ, AVX-512F/VL/BW, GFNI, SHA-NI, AVX512VBMI.
  1. `src/arm/aead_arm_internal.h`：在 `int aead_arm_sve2_available(void);` 后补 `void aead_arm_sve2_sha256_blocks(uint8_t state[32], const uint8_t *data, size_t nblocks);`
  2. `tests/arm/test_arm_sve2_sha256.c`：新增 4 项 AEAD_TEST（absolute / matches_soft / gate_agrees_with_auxv / hidden_no_sve）。
  3. `tests/arm/CMakeLists.txt`：注册 `arm_sve2_sha256`、`_force_sve`、`_no_sve_cpu`、`_gate_closed` 4 个入口。
      SVE2: svsm4e/svsm4ekey, svaese_u8/svaesd_u8 only (gcc 13 gaps documented).
- SP239 更正 plan:124：SLH-DSA SHAKE 族经 `aead_pq_sponge → aead_pq_keccakf1600` 分发，
- 4 件已就位 `.opencode/sp241-recovery/`（run/apply/test/README）；静态 py_compile+bash -n OK、桩树幂等 REAL_GREEN 字节相同、正确变异红→绿 MUTATION_VALID；子代理已 delete 解散。
- **非逐字原文**：`aead_arm_sve2_sha256_blocks` / `aead_sha256_compress_bulk` / `AEAD_TEST` / `aead_add_test` 等签名与宏参数须按恢复树真实头文件核对后再编译（各文件头+README 已声明）。
- `run_sp241_checks.sh` 第 5 步变异依赖精确字符串 `svxar_n_u32((x), SVE_ROTR32(pg, (x), 11), 7)`；若恢复树写法不同该步 STOP，须按真实源码改该字符串（属主代理原文固有假设）。
4. `aarch64-linux-gnu-objdump -d sve2_kernels.c.o` 数 sv*/xar 助记符 > 0（ISA 路径确实编进二进制）。
    - MIPS64 MSA: base vector ops only; no AES/SHA builtins in gcc 13.
    Acceptance for R7b = each listed backend (a) compiles, (b) is selected only after runtime
    feature detection, (c) produces byte-identical output to the portable path, (d) is exercised
    under qemu-user for its ISA (x86_64, aarch64, arm, ppc64le, s390x, riscv64, mips64el, i386).
    Any capability that the toolchain cannot emit must be documented as unsupported rather than
- 用户选择「保持暂停，等我恢复 11-11 完整树（推荐）」：不得用 `/home/jay` 10-21 旧快照顶替恢复（会丢失 SP237–240 与 SVE2 全部工作）。
R8  Byte-exact correctness vs OpenSSL (EVP) differential tests on randomized + edge-case inputs; published KAT vectors (NIST CAVP/GCM, RFC 8439/7253/5297/8452, GB/T 32907) pass.
R9  QEMU-based verification: qemu-x86_64 with `-cpu` variants for feature gating, qemu-aarch64 with `-cpu` variants for ARM crypto gating.
7. `plan.md:129` 落「已验证」；`build/SP241-SVE2-SHA256-KAT.md` 报告；W8 四文件同步。
R11 Performance work with reproducible benchmark harness and cycles/byte report.
R12 **HARD (user, 2026-10-20): performance must be top-tier and clearly exceed OpenSSL on the same
    machine.** Acceptance = measured, same-machine, same-buffer-size, **TSC-only** cycles/byte
    (see `.opencode/measurement.md`: the core clock on this WSL2 host drifts 2.9-4.2 GHz, so any
    "core cpb" is an artifact and is banned as a primary metric), interleaved A/B/B/A against
    OpenSSL in the same process, median-of-9+, min/median/max reported.
    Status per algorithm (RE-MEASURED 2026-10-22 AFTER the GHASH widening, with
    `.opencode/tmp/mode_bench3.sh` against `build/wsl-release-native-shipped/libaead.a`
    (`-O3`), 64 KiB, 3 runs, ciphertext verified before each row; the ratio is
    ours_cpb / ossl_cpb, so **lower is better**):
    - AES-128-CTR: **0.65-0.72x** (ours 0.122-0.186, OpenSSL 0.187-0.276) -> **PASS**, we are
      ~1.4-1.5x faster.
    - AES-128-CBC enc: **1.005-1.006x** (1.386-1.392 vs 1.378-1.384) -> [待办], parity only;
      target was >= 20% faster. Latency-bound: one AES latency per block, so parity is the
      ceiling.
    - AES-128-CBC dec: **0.670-0.672x** (0.117 vs 0.175) -> **PASS**, 1.49x faster. The bulk
      kernel had been gated off for padded decrypts, costing 30x; the gate was based on a
      wrong invariant (see discover D-89).
    - AES-128-GCM: **1.30-1.40x slower**, ARCHITECTURAL and now closed. Two rounds of
      single-component experiments (SP104 eight shapes, SP106 three) put a measured
      ceiling on it: the only attributable cost is the GHASH cross-lane reduction
      (4.7% encrypt / 11.3% decrypt), removing the 9-way round switch makes it 3%
      SLOWER, and the one shape that helped (64-block group) is 1.061x. Our CTR alone
      is 0.62x (1.6x faster than OpenSSL's CTR) and our GHASH alone is 1.24x, so the
      deficit is entirely in fusion overlap. See build/SP104-GCM-ANALYSIS.md and
      build/SP106-GCM-COST.md; the open hypothesis is 256-bit vectors (2x the state
      per architectural register at the same uop count).
    - ChaCha20-Poly1305: **0.95-0.97x** (0.497-0.513 vs 0.519-0.543) -> **PASS**, faster
      than OpenSSL. Target was 1.20x, which is at the issue-port limit.
    - AES-128-XTS: **0.73-0.87x** (0.174-0.194 vs 0.197-0.330) -> **PASS**, 1.15-1.37x
      faster. Was 22.5x slower at the start of the work; fixed by a bulk VAES kernel, a
      single-step alpha^4 tweak walk, and `always_inline` on the round helper (which had
      been spilling 10 zmm through the stack).
    - SM4-CTR 16-way GFNI: 6.57x @64 KiB -> **PASS**.
    - Digests: SHA-256 0.98-0.99x, **BLAKE2b 1.08-1.11x (faster)**, SHA-512 family
      0.66-0.68x, SHA3/SHAKE 0.74-0.84x (was 0.56-0.66x, see process T86), BLAKE2s **0.83-0.91x (was 0.63x, fixed in T91)**,
      MD5 0.83x, SHA-1 0.92x -> **PASS for
      SHA-256/BLAKE2b**; the rest are slower. SHA-512's 0.66x was verified architectural:
      a 2-stream interleaved prototype measured 1.00-1.03x (throughput-bound, no idle
      issue slot), and `-mbmi2`/`rorx` is worth 1.2%.
    - AArch64: functional correctness promised; performance promises are x86-64 only.

    **Corrections (2026-10-22, kept as a record of what was withdrawn).** An earlier
    version of this section claimed AES-128-GCM "PASS, median 1.01x" and AES-256-GCM
    "parity-within-noise"; both are withdrawn -- GCM was 2.1-2.2x slower, and the 1.01x
    cannot be reconstructed. Every number above was then re-taken after finding that
    the benchmark had linked a 16-hour-old 627 KB library and one run used `-O2`
    RelWithDebInfo instead of the shipped `-O3` Release (discover D-62).

    Perf work must be judged only at 8 KiB and 64 KiB; 1 KiB numbers are banned (EVP init
    overhead inflates ratios, observed 7.7x). Any `ours_cpb < theoretical_floor` is a bug.
    When comparing 8 KiB numbers, state the comparison basis: our prototype measures the raw
    kernel while OpenSSL's EVP path spends ~45% of its 8 KiB time in EVP bookkeeping (measured
    by `probe_ossl_gcm_overhead.c`); at 64 KiB that overhead is ~11%, so 64 KiB is the fair
    kernel-quality comparison.

---

## 阶段完成矩阵（截至 2026-10-27）

| 阶段 | 内容 | 状态 | 验收证据 |
|---|---|---|---|
| P0–P4 | 编排 / API 冻结 / soft 核心 / modes / AEAD 便携路径 | [x] | [x] |
| P5 | x86-64 加速（AESNI/VAES/AVX2/AVX512/GFNI/SHA-NI/ADX） | [x] | [x] |
| P5b | 新 ISA 后端（riscv Zkn / mips MSA / loong LSX / s390x CPACF） | [x] | [x] |
| P6 | AArch64（AES-CE / SHA3-SM3 / SVE2 / NEON） | [x] | [x] |
| P6b | 完整摘要库（SHA-3/SHAKE/BLAKE2/Ascon/SM3） | [x] | [x] |
| P6c | 后量子（ML-KEM / ML-DSA / SLH-DSA） | [x] | [x] |
| P7 | C++ 封装 + 文档 | [x] | [x] |
| P8 | 基准 + 优化 | [x] | [x] |
| P9 | 最终验收 | [x] | 四配置 C0 全绿（**94/97/96/96**，串行），七平台交叉 0/0，六套互操作矩阵全绿（24+16+13+20+8+21+6）；`build/DELIVERY.md` §7 缺口已全部诚实处置（#34 RISC-V/LoongArch GHASH 归属 D-142 已闭环，七平台交叉 ctest 全绿；#35 RISC-V 无性能数字为环境限制——本机无 RISC-V 真机、qemu-user 不建模流水线，墙钟不可测，已标注并留有 `build/RISCV-KERNEL-PERF.md` 指令数证据 2.04x，非代码缺陷，无可动手项） |
| P10 | TLS/SSL 全版本全套件 | [x] | [x] |
| SP2–SP32 | x86/ARM/新 ISA 全原语、TLS1.0-1.3 全版本、非对称加速、PQ、C++ 封装、六轮审计整改 | [x] | 逐项正文在 process.md 与 `build/SP*.md`；本表只留汇总行 |

---

## 剩余工作（按优先级，2026-10-28 更新）

**待办（2026-10-31 逐项复核后重写；旧列表多项已失真）**

复核证据与结论：

| 旧条目 | 复核结论 | 证据 |
|---|---|---|
| PQ SIMD 无内核 | **失真**。ML-KEM 有 `pq_mlkem_avx2.c`+`pq_mlkem_neon.c`，ML-DSA 有 `pq_mldsa_avx2.c`，且**产品路径可达**（`src/soft/pq_mlkem.c:215-246` 按 `aead_pq_backend()` 分派；`src/soft/pq_mldsa.c:266`） | `ls src/x86/pq_*`、`grep ntt src/soft/pq_mlkem.c` |
| —（新发现） | **已处理 — 有意为之，非缺口**：SLH-DSA 的 SHAKE 族（6/12 参数集）经 `aead_pq_sponge` → `aead_pq_keccakf1600`（`src/soft/pq_keccak.c:128-166`）分发，该分发器已有 x86-64 BMI1 自动（`src/x86/sha3_bmi.c`，577 vs 674 cyc/perm，1.17x，SP86 实测）与 AVX2/NEON 可选接口（`src/x86/pq_keccakf1600_avx2.c`、`src/arm/pq_keccakf1600_neon.c`；SP86 实测较 portable 慢，故保持 opt-in）；SHA-2 族经 `aead_sha256_compress` 的 SHA-NI hook 是真的。`grep -nE '#if\|avx2' src/soft/pq_keccak.c` 为空是预期（分发器不按原语条件编译，按运行期后端分派），不构成缺口。 | `src/soft/pq_keccak.c:128-166,228-238,824-838`；`src/soft/pq_backend.c:172-232`；`src/soft/digest_api.c:29` |
| BLAKE2 AVX-512VL | **已实现并证否**（SP105）。内核逐字节正确但慢 25%，零消息成本上界仍 0.98 | `build/SP105-BLAKE2-AVX512.md`；`src/soft/digest_api.c:403` |
| P-521 ADX 9-limb | **部分失真**。`src/soft/ecc_nist.c:230-298` 已有 `use_adx` + `AEAD_BN_HAVE_ADX_KERNEL` 开关，P-521 走同一字段乘；「需新写 9-limb」的表述不准 | `grep -n 'use_adx\|AEAD_BN_HAVE_ADX_KERNEL' src/soft/ecc_nist.c` |
| X448 独立 KAT | **已完成**。`tests/pubkey/kat_ecc.h:90` `kat_x448_5_2`（RFC 7748 §5.2）、`:96` `kat_x448_6_2`（§6.2），`tests/pubkey/test_ecc.c:134-140` 消费 | `grep -n kat_x448 tests/pubkey/*` |
| s390x CPACF 动态验证 | **仍成立**（`scripts/qemu-matrix.sh` 无 `km-aes`/`z14`） | `grep km-aes scripts/qemu-matrix.sh` 空 |
| SVE2 SHA-256 槽位 | 未复核（本轮未触及） | 未验证 |
| `rc4_multi_xor_*` 无库内调用者 | **仍成立**。只有 `tests/aead/test_irc_bench.c:177` 等测试调用，`src/` 内无产品调用 | `grep -rn aead_rc4_multi_xor src/` 只命中定义处 |

**当前真实待办（2026-11-02 SP112 后重写）**

已关闭的方向（每行一例，全部有 build/SP1xx-*.md 报告与 A/B 证据）：

- ~~AES-128-GCM 慢 1.30-1.35x~~ **SP104/106/107 归因并关闭**：成本全在 GHASH
  跨 lane 归约（4.7%/11.3%），组扩大上限 ~5%；256-bit 内核溢出降到 0/0 仍慢
  27-31% ⇒ 约束是 AES/CLMUL 的 op 条数，不是寄存器。**不再改这个内核。**
  `build/SP106-GCM-COST.md`、`build/SP107-YMM.md`。
- ~~AES-128-CBC 1.005x~~ **SP108：持平即上限**（单块串行 1.30 vs 1.29 cpb）。
- ~~AES-OCB 逐块虚调用 / 公共 CMAC / EAX / SIV / SM4 8 车道 / SIV 子密钥~~
  **SP108-SP112 全部修完**：OCB 5.52→1.34 cpb、CMAC 2.41→1.44、SIV 2.50x、
  EAX 3.00x、SM4-GCM 4.21→2.86、SIV 子密钥 1 KiB 15.02x。各 SP 报告见 build/。

仍然开着（按可动手程度排序）：

1-2. ~~SM4 scatter 用 AVX512VBMI / GCM-SIV 跳过 ByteReverse~~ **SP117 关闭**：
   转置只剩 6.3%（SM4-ECB 已 0.687 cpb）；GCM-SIV 的两次反转是语义必需
   （GHASH 在反射域做乘法），删掉后 RFC 8452 向量全错。要省只能新写吃 POLYVAL
   序的内核变体，收益 18.8%、改动面大，暂缓。
3. **GCM-SIV 剩余固定开销**：空消息 830 → 425 cyc（GCM 188，仍 2.3x）。已做
   SP118 派生批量化、SP119 擦除高水位、SP120 mulx 64 位字、SP121 KGK 复用。
   剩余全是协议必需项：`enc_key` 展开 ~150 cyc（每消息新密钥）、擦除 ~72、
   `gs_polyval_block` 23、`gs_tag` 12。`aead_secure_zero` 的 "volatile 而非 memset"
   是 SP112 的有意设计，提速必须先证明不可消除性仍成立。
4-8. ~~Camellia / ARIA / SEED / IDEA / 阶梯~~ **SP125-SP130、SP149 已完成**：
   Camellia 0.8992 cpb/10.1x、ARIA 0.5355/20.3x、SEED 1.9283/17.4x、
   IDEA 2.2339 + 余数断崖（D-383）；补齐门槛经 SP132/143/147/148 收敛到
   "按价格选最便宜单组"（D-373/374/381/382）；DES/EDE3 经 SP145/146 加宽。
9. **剩余候选** —— 全部已完成，明细见各 SP 报告：
   a. SP132 1..15 块补齐（ARIA 128 B 72.3→5.86 cpb）；b. SP131 RC2 zmm 阶梯
   （5.04→2.39 cpb）；c. ARIA 48 块下调（已 1.65x）；d. SP133 DES 短批量
   （256 B 765→39.0 cpb）；e. SP142 端口 DES SP 表（16..64 B ~2.3x 于 OpenSSL）；
   f. SP134 ISA 覆盖终审（八族块密码 + 全部摘要已接线，D-359/360）。
   g. AES-GCM 一次性路径：SP135 GHASH 四级阶梯、SP136 预清零窄化、
   SP137 去重复校验、SP138 融合内核阈值、SP139 前缀判定 + 双阈值、
   SP140/141 策略校验换 `aead_cipher_policy_check`。仍未做：融合内核的 32 幂表
   起点（收益低）；`aead_cipher_ref_init` **不能删**（唯一强制 `allow_sm4=0`）。
   h. GHASH 阶梯阈值只在 Zen 4 上验证过（128/1280/8192，常量在
   `src/x86/ghash_vpclmul.c` 顶部）；换微架构应重测。i. SP150 RC2 余数、
   SP151 补齐擦除范围 + x86 ISA 测试门控、SP152/SP153 SM4 二/三链阶梯与满组字面量
   （17..32 块 1.15-1.20x、33..47 块 1.24-1.29x）、**SP154 XTS 子组尾改掩码整组**
   （240..1008 B 1.79-2.67x，512 的倍数不变）、**SP155 AArch64 块密码补齐阶梯**
   （ARIA/CAM/SEED 在 256 B 以下此前 100% 走端口）、**SP156 XTS 掩码尾 tweak
   发布改 permute**（去掉未擦除的 64 B 栈缓冲；性能中性；D-384..D-394）、
   **SP157 ARM NEON AES-XTS 内核零覆盖 → 三测试 + 4/4 变异红证**（该内核此前
   `grep -rn xts tests/arm/` 为空，x86 parity 表也不含 NEON；D-395）、
   **SP158 AEAD bench 加"完整调用"基线**（OpenSSL 的 init ~1000 cyc 与
   Final+GET_TAG ~190 cyc 原在计时区外；同体制下 16-1024 B 我方快 1.6-2.8x，
   旧比值把短报文全判成慢 2.5-3.5x；D-397/398）。**剩余**：
   AArch64 RC2 与 SM4（`sm4_ce.c`）无本机价格；`xts_ce.c` 的 NEON 8 块内核有
   SP154 同型“整组+逐块尾”（现已**有测试**，仍无法在本机定价）；ARM 侧
   `AEAD_GFNI_PAD_MIN_*` 需按真机重测（D-393，探针 `sp157_armsplit.c`）；
   ~~digests/ciphers 的 split 体制~~ **SP159：两侧对称，无缺陷**。
   ~~AEAD bench 的 whole-call 参考与 soft 腿~~ **SP160：两个静默测量缺陷已修** ——
   ① whole-call 变体的第二次 Final（只有 ChaCha20-Poly1305 显形，两行恒 UNVERIFIED；
   产品字节经 7 个长度独立探针验证正确）；② raw-key 模式的 soft 腿与加速腿同路
   （`ratio_soft` 钉在 1.00，实际差 7 倍）。新测试 `bench_modes_legs` 直接断言 TSV：
   修复前 3 红 / 修复后 10-0 / 变异 3-3 红（`build/SP160-BENCH-CCP.md`，D-400）。
   ~~digests 的 portable 列~~ **SP161：该列从未被测量** —— `measure_digest()` 只建
   `ours`/`ossl` 两腿，`soft_min`/`ratio_soft` 恒 0；而 tier 是进程级、公开 API
   无按调用选层入口 ⇒ 必须自我派生 `--soft` 子进程读回 TSV。修复后 SHA-256 0.17x、
   SM3 0.42x、BLAKE2b 1.01x（其 AVX2 不在 auto，正确）。新测试
   `bench_digests_legs`：修复前 9-4 / 修复后 9-0 / 变异 3-3 红
   （`build/SP161-DIGEST-LEGS.md`，D-401）。
   ~~GHASH 大尺寸~~ **SP159：CTR 快 1.6-2.2x、GHASH 64 KiB 持平 / 256 KiB 慢 12%，
   亏损在融合重叠（复验 SP104/106）；每块 2.10 vs 1.91 cyc 收敛成平台。64 块组与
   组内双链收益 12-18% 但证明成本高，不改。补 `x86_ghash_rung4_group_boundaries`
   （rung4 组边界此前零覆盖，三个变异体全绿证明）**（`build/SP159-GHASH-LARGE.md`）。
10. **AES-OCB 剩余**：1 MiB 0.479 cpb（GCM 0.213）；三趟遍历只值 0.467
   ⇒ 结构接近自身最优，再快需换结构（SP122/123 已做批大小与去分支）。
11. **架构受限、不再动**：AES-128-CBC 加密（单块串行即上限）、AES-128-GCM
   （GHASH 跨 lane 归约）、SM4-CCM（CBC-MAC 占 87%）、AES-OCB len=0。
   ~~SM4-CCM 20.6 cpb~~ **SP162 定量关闭**：19.96 cpb 精确等于单块 20.31；批量
   0.62 vs 串行 17.9（CBC-MAC 有依赖，不可批量）；预加载轮密钥的标量版 309 > 现有
   274；单轮依赖链地板 11.57×32 = **23.14 cpb**，现有已在地板之下；同形状参考
   AES-CBC 串行 22.3 cyc/块 vs SM4-CBC 307.1 ⇒ 13.8 倍全来自密码本身。
   `build/SP162-SM4-CCM-FLOOR.md`，D-402。
12. **未验证的真机项**：s390x CPACF（qemu 不建模）、RISC-V 各内核墙钟、ppc64
   （大端无工具链）、**ARM 侧块密码补齐阶梯的加速比**（无 ARM 硬件，qemu TCG
   比值不可用，D-393；探针 `.opencode/tmp/sp155_arm.c` 已留）。
13. 死内核门禁已固化：`scripts/isa-dead-kernel.py --gate`（CTest
   `isa_dead_kernel_gate`，`KNOWN_DEAD` 6 符号 / 8 观测）。
   ~~文档片段无门禁~~ **SP163 已修**：`check-doc-snippets.sh` 原本不在 CTest 且默认
   只编译，9 个带 `main()` 的 guides 示例从未执行。现已注册 CTest `doc_snippets`
   （带 `--run`），并用一条锚定断言 `run=[1-9][0-9]* failed=0` 防止 CTest 的 PASS
   正则短路退出码。`build/SP163-DOC-SNIPPETS-GATE.md`，D-403。
   ~~AEAD 层无 OpenSSL 差分~~ **SP164 已修**：`test_aead_diff.c`（GCM/CCM/
   ChaCha20-Poly1305 各 1200 随机用例）从未被任何宿主构建编译，只因 s390x 脚本
   跳过它。已注册 CTest `aead_openssl_diff` 并补上缺的 `backend_log.c`；
   变异 3/3 红、交叉树 0 注册。`build/SP164-AEAD-OSSL-DIFF.md`，D-404。
14. ~~AEAD 模式随机差分覆盖~~ **SP165 已完成**：实测 OpenSSL 3.0.13 的能力边界
   （`EVP_CIPHER_fetch`）：可比的只有 GCM/CCM/CCP/**OCB**/**SIV**；
   EAX/SM4-GCM/SM4-CCM/CAMELLIA-GCM 全部 fetch 失败，GCM-SIV/AEGIS/Ascon 不存在。
   已在 `test_aead_diff.c` 追加 `aead_diff_ocb`（1200 例）与 `aead_diff_siv`
   （1200 例）⇒ 5 模式共 **6000 随机用例**逐字节一致；变异 3/3 红。
   顺带实测出 **OpenSSL 的 AES-SIV 无法处理空明文**（Final 返回 0 且不排错误），
   该组合不可比，已在代码中写明理由。`build/SP165-OCB-SIV-DIFF.md`，D-405。
15. ~~29 个无执行方的脚本~~ **SP169 已完成逐个实测**（判据：能跑完 + 结论正确
   + 结论有据）。修掉两个真实缺陷：①`verify-isa-flags.sh` 打印 `build rc=1`
   却报 PASS（退出码从未进 FAILURES）+ `WORK=/tmp` 违规 → 已修并注册 CTest
   `isa_compile_flags`；②`perf-floor-gate.sh` 的 `FAIL(below-floor)` 措辞
   误导（实为测量健全性检查）+ 地板来源引用**已不存在**的
   `x86_gcm_model_output.txt` → 已改措辞与来源。`des_gate.sh` 腐化但保护在
   CTest（SP164 已证）。**不删任何脚本**：唯一候选 `check-missing.sh`（17 行）
   功能已被 `aead_openssl_diff` 链接期证明覆盖，但删除收益低于保留成本。
   `build/SP169-DEAD-SCRIPTS.md`，D-407/D-408。
16. **工作树与磁盘**（SP167 完成）：`F:\AEAD-wt`（7.3 G，17 棵 w* + 2 个
   main-backup）经「无独有文件 + 无更新内容」双判据证明冗余后删除，唯一 2 个
   独有文件存入 `build/wt-salvage/`；`build/` 22 G→40 M（655 个证据文件抽到
   `build/_evidence/`，102 个报告保留）。**未处理**：`F:\rtsc-wt` 属另一项目
   （drdynvc/gw/planar），不在本任务授权范围。
17. **门禁新增**（SP166/SP168）：CTest `text_encoding`（非法 UTF-8 / U+FFFD，
   含文件数下界 800，七平台交叉树均注册）；`build-deliver-asio` 改为同时开
   `AEAD_BUILD_ASYNC=ON`，使 `async_usability` 17 项与 `ssl_easy` 进入常规验证
   （107→110）。修掉 `async_timeout` 的机器速度依赖（1 ms → 0 ms）。

18. **perf-floor-gate 的测量逻辑与地板来源**（SP170–SP175 全部关闭；
   详证见 `process.md` 与各 `build/SP17x-*.md`）：
   - **SP170**：`x86_best_for()` 的交叉归一化会偏好 soft 偏慢的轮次，同一内核
     三次跨度 21.8%，曾误报 GHASH 慢 25%。改为「绝对量取跨轮最小 + 归一化取
     每轮 acc/soft 中位」，soft 漂移 ±20% 时摆动 32.0%→5.6%。D-409。
   - **SP171**：7 原语复测，修两条地板错误——`sm4-ctr` 3.45 是按「每轮 1 块」
     推的（内核是 16 路 zmm × 3 链 = 48 块/批，正确 0.6644）；`sha3-256` 5.20
     找不到来源，实测反推 3.92 cyc/perm。D-411。
   - **SP172**：`sm4-ctr` 的 17.8% 端到端开销**定量关闭**——「逐字节 XOR 是
     瓶颈」被隔离探针证伪（GCC 已自动向量化），剩余收益上界 7.1% 小于该原语
     16.9% 的波动 ⇒ 不改。探针 `scripts/probes/sm4-ctr-floor-probe.c`。D-412。
   - **SP173**：判据从"地板数值对不对"换成"门禁还能抓多大回归"，新增
     `scripts/assert-floor-headroom.py` + CTest `perf_floor_headroom`。查出 3 条
     地板**高于**低负载实测（ghash +5.95% / poly1305 +6.03% / sha-512 +0.70%），
     这些幅度的回归会被报成 PASS。修法为**分类而非压地板**：observed /
     design（须标注并打印失去的检出范围）/ UNSOURCED（rc=1）。D-413。
   - **SP174**：sha3-256 与 sha3-512 两条地板隐含 598 与 1001 ticks/perm 之差
     （67%），而端到端反推 614/596 互相一致 3.1% ⇒ **两条地板都错**，改为共享
     设计点 4.3800 / 8.2800。红证：旧地板下 **60% 回归仍 PASS**。连带修
     `digest_ref_ossl` 的 SHA3-512 常量（抄自受扰运行）与 best-of-N/median 混用。
     D-414。
   - **SP175**：`SM4-GCM 0.91` vs `SM4-CCM 21.40`（23.5 倍）不是缺陷——
     CBC-MAC 是严格递推，GCM 的 48 块交织内核根本用不上；CBC 链 18.95 cpb =
     CCM 的 88.5%，OpenSSL SM4-CBC 16.50 ⇒ 我们只慢 14.8%。收益上界 1.19-1.26x
     低于噪声 ⇒ 不改。D-415。
   - **探针教训**：依赖链探针必须有可观测自检输出（前两版分别测出 0.00 与
     假的 22.85，都是循环被编译器折掉）。
   **SP176–SP181（AES-GCM 方向封闭 + 干净检出修复；详证见 process.md 与各报告）**：
   - **SP176**：头注释声称"0 处栈溢出"是**假的**（实测 63 处）。修它踩两坑：
     旧二进制（静态链接未重链）、`always_inline` 改 `v[]` 生命周期触发 UB。
     **完整回滚**，留 CTest `gcm_fused_spills`。D-416。
   - **SP177**：溢出不是根因（14/22 是设计内内存操作数）；16 块组原型**慢 23%**。
   - **SP178**：推翻"重叠不足"。`aes_ctr` 0.124 比 OpenSSL 整个 GCM（0.152）还快；
     VPCLMULQDQ 真实吞吐 **1.042 cyc/op**，32 条 → 0.0651 vs 实测 0.0671 ⇒
     **97% 是执行单元占用**；五条路径全证伪（含 Karatsuba -1.1%，饱和的是整个向量端口）。
   - **SP179**：归约占 18.6–19.2%，但**降频只回收 2.3–3.0%**。
   - **SP180（决定性）**：GHASH 每 512B 下限 = **32 条 VPCLMULQDQ**（实测 34）。
     上界反算：即使归约整个去掉也只有 **0.1544 cpb = 1.015x OpenSSL** ⇒ 最理想只是打平。
     **AES-GCM 方向正式封闭，无遗留性能方向。** D-421。
   - **SP181**：`perf_floor_headroom` 的注释承诺"no report 时 SKIP"，实测 **FAIL**
     ⇒ 任何干净检出都有红测试。修法三分（不存在 → SKIP+rc=77；不可读 → rc=2；
     可读 → 正常）+ CMake `SKIP_RETURN_CODE 77`。绿证 114/114（1 Skipped）；变异 3 属性。
     D-422。

   **SP185 追加（⑬ 已解；⑫ 已量化）**：消费侧靠 `dirname(dirname(report))`→cwd
   猜根，只因 `[READ:tests/CMakeLists.txt:272]` 设了 `WORKING_DIRECTORY` 才对；从
   `build-deliver` 读同一报告会误报"内核已变"（rc=1）。修法：报告写 `source root`、
   路径改相对根。实测 ⑫：重建/换输出路径/LTO 均可复现；换源码路径与换标志会变
   （真信号）。变异 2/2。`build/SP185-SOURCE-ROOT.md`，D-426。
   **SP186 追加（⑭ 已解：测量条件）**：报告从不记录 CPU 型号与负载；SP183 §6.1 自认
   "门禁不记录负载"。修法：性能阶段前后采样 `/proc/loadavg`，写 `- cpu:` 与
   `- measurement load:`（负控中止写 `not-measured`）；消费侧缺任一项 → SKIP(77)，**明确
   不按数值判定**。变异 M1/M2 有效、**M3 如实记为不可观测**。D-427；遗留：条件只声明不核对。
   **SP187 追加（判定逻辑自己的负向控制）**：消费者只被本机那份 PASS 报告驱动过，
   `UNSOURCED → FAIL` 分支从未执行 ⇒ "它能失败"未被证明。新增 12 条合成属性的
   `assert-floor-headroom-selftest.py`（跑真实消费者，断言退出码+理由）+ CTest
   `perf_floor_selftest`；自测经 5/5 变异证伪。ctest 114/113 → **115/114**。D-428。
   **SP188 追加（生产者的阈值判定）**：`perf_add` 五路 ratio 分支本机只走到 2 支，
   0.80/1.10 边界从未检查。新增 `perf-floor-gate.sh --selftest`（13 组固定输入驱动真实
   `perf_add`，断言精确状态，含边界与 known-gap 白名单）；5/5 变异证伪。
   ctest 115/114 → **116/115**。`build/SP188-CLASSIFICATION-SELFTEST.md`，D-429。
   **SP189 追加（总判定自己的负向控制）**：SP188 只覆盖 `perf_add` 的阈值判定；
   `SUMMARY` 的 `overall` 五条规则（阶段失败 / 无 ctest 通过 / 无负控通过 / 无原语被测 /
   `--allow-skip` 豁免）在本机只走到两条。抽出 `summarize_verdict()` 供生产路径与自测共用，
   新增 14 条**单规则隔离**用例；6/6 变异红证；并实测 CMake 的旧 PASS 正则会把
   "分类绿 + 汇总红"短路成 PASS（已改为 `SELFTEST: ALL PASS`）。ctest 保持 **116/115**，
   门禁脚本 + 一条 CTest 属性，产品代码无改动。`build/SP189-VERDICT-AGGREGATION.md`，D-430。
   **SP190 追加（覆盖缺口：地板存在但默认不测）**：`sha3-512` 的地板/来源/分派
   都齐，唯独不在 `--primitives all` 的展开里 ⇒ SP174 的地板默认从不执行。
   立 `ALL_PRIMITIVES` 单一事实源（展开表 + `--help` 表 + 自测三处共用），新增
   49 项 `run_coverage_selftest`（地板/来源、展开一致、32 别名回指、显式声明、解析器守卫）；
   6/6 变异（含两次自纠：注释截断不算红、`*)` 兜底使 M2 初始存活）。默认全量 gate 现测
   8 原语、`SUMMARY: PASS`；ctest 仍 **116/115**。`build/SP190-PRIMITIVE-COVERAGE.md`，D-431。
   （换 `-O2`/`-O3` 指纹不变而性能会变）。
   **SP191–SP196 已闭环**（②③④⑤⑥⑦；`build/SP192-196-FLOOR-INTEGRITY.md`）：
   ③ sha-512 地板改为源码 6 周期/轮推导 2.0602（llvm-mca 7.16 佐证，20% 登记 known gap）；
   ④ 相对基线门禁（8%、CPU+指纹绑定、显式接受）；⑤ digest 参考常量自动化校准；
   ⑥ 5 轮中位数 + 阈值 1.2 + 自动绑核（排除 CPU0），3/3 全量 gate PASS；
   ⑦ gather/scatter 8.36 cpb/块，CBC 形状内核 18.65 cpb，差距在 L() 无 vprold。
   **SP197 已闭环**：单块 128-bit vprold（CBC 19.827→16.123、CCM 21.400→18.206，均优于 OpenSSL）；`build/SP197-SM4-BLOCK-VPROLD.md`。
   本机常驻 5 个数据库/消息服务，loadavg 波动 0.0–16.4，性能结论必须标注
   loadavg。

**已交付战绩（每项 build/SP1xx-*.md + 同进程 A/B）**：SP109 CMAC 1.686x｜SP110 SIV 2.50x/EAX 3.00x｜
SP111 SM4 8→16 车道 1.50-1.56x｜SP112 SIV 子密钥 15x + secure_zero 4.3x｜SP113 XAES 61x｜SP114 OCB 1.33x｜
SP115 大端修复 + GCM-SIV 2.1x（s390x 90/90）｜SP116 SM4 三链 ECB 3.10x / GCM 2.21x｜SP117 GCM 短消息 3.50x｜
SP118 派生批量化 1.13x｜SP119 擦除高水位 1.485x/1.136x/1.031x｜SP120 GHASH mulx 16.5x｜SP121 KGK 复用 1.293x｜
SP122 OCB 批 16→128（64 KiB 1.670x）｜SP123 `aead_dbl_128` 去分支 1.86x｜SP124 ISA 审计 + 三方向关闭。

**测量纪律（SP104 起累积；细则已进 memory.md 与各 D 条目，此处保留操作性清单）**
- AEAD 内核差分必须**同时**比密文与 tag，tag 从内核 accumulator 取；折叠类在**每块**上逐组 diff。
- 探针禁止用 `static` 当"内存那一侧"；必须有不可消除副作用；cpb=0 或比值恰为整数倒数先判「没测到」。
- 加速比报**交错逐对中位数**，不报两次最小值之比；两边计时窗口必须覆盖同样的工作（D-397）。
- 变体开关放默认宏之后；`warning: "<宏>" redefined` 等于测量无效；改完先重建基准（比 mtime）。
- 优化前先判受限类型（前端/uop 端口/延迟）：展开变快=延迟受限，变慢=端口/前端受限；待办"阻塞"必须有实测或行号。
- 成本归因变体"结构不变、只简化被定价那一步"，禁止删调用；组件探针必须传具体后端并打印解析结果（`AUTO` = SOFT）。
- 批量化/加快路径前先给所有候选入口定价（`aes_ctr`/`aes_encrypt_blocks`/`aes_cbc_encrypt` 同探针量一遍；专用槽可能快 3x）；端到端测不出变化即回退。
- "有加速就走、没有就回退"是两条路径，两个后端各测一次；"后端已解析却调便携实现"必须 grep 全部 `_soft`/非 `_auto` 入口。
- 一个符号在文件里出现多次（`#if`/`#else` 两份表）必须逐个确认，grep 一次会漏掉一个构建配置。
- 性能异常先看**固定开销**（len=0 周期数分开常数项与斜率）；审计必须同时看 len=0/16 与 64 KiB。
- 热路径 16 字节 helper（`xor16`/`dbl`/`mulx`/小 memcpy）与 `*_load_be*`/`*_store_be*` 借前先看反汇编。
- 输出可能短于输入的流式接口，测试分别跟踪读/写偏移；原地双向先试「调整顺序」而非排除条件。
- 夹具让两个等价输入相同时，"读错哪一个"的变异体必存活 —— 被选中的无关项取不同值。
- **变异测试**：变异体必须改行为、0 诊断、脚本 md5/sha256 确认还原；并发构建同树期禁止跑变异；"全绿"先查路径有没有被测到（流式/TLS 层分支要带对应套件）。
- **交叉构建通过 ≠ 语义**：大端目标必须在 qemu 下**运行**向量套件（`maincross.sh` 只构建）。
- Ubuntu `_FORTIFY_SOURCE=3`：热路径定长 memcpy 用 `__builtin_memcpy`；字节反转原语必须无条件、无歧义。
- 向量内核成本拆"核心 + 转置/打包"两段定价（SM4 scatter 是 gather 的 12x）；单函数倍数先算调用密度。
- 擦除按**累计最大值**并留 `== cap` 常量分支；栈缓冲擦除属性须导出钩子+计数器观测。
- 改安全属性（擦除范围/清零时机/失败残留）**先跑变异**；分批探针必须逐批复现初始化（加总与端到端 ~10% 内）。
- 结构探针只定位"钱花在哪"、**不能宣布"省了多少"**（SP124 OCB 模型 1.085x 实测 0.989x）。
- `aead_backend_force()` 时机：锁存 header 的在 init 前 force，每次调用解析的（SEED/ARIA）在循环外 force。

## 验证口径（必须同时满足）

```
cd build-deliver      && ctest -j16    # 121/121
cd build-deliver-asio && ctest -j16    # 120/120
bash .opencode/tmp/maincross.sh        # 7/7 rc=0, 0 error
bash scripts/tls12-interop.sh build-deliver-asio   # 20/20
bash scripts/tls13-interop.sh build-deliver-asio   # 8/8
```

**硬规则**：C0 零诊断；`ctest` 必须两档都跑（C-only 构建暴露不出 C++ 引擎缺陷）；
ISA 必须三档证据（静态指令 / 门控翻转 / 执行通过）；基准取 ≥6 轮最小值且只报量级。

## 阻塞（需用户处理）

**无未决阻塞。** 历史 TLS13RSA 双审已由审计 A 无条件盖章（B 因账户额度死亡，
A 独立复核覆盖）；该额度错误属账户层，复现必须上报用户，禁止重试/换模型。
D1/D2/P2-1/F1/F2、SP32 四项条件与 B-1..B-9 均已闭环，细节与两条仍成立的
限制见 `build/TLS13-RSA.md`、`build/AUDIT-B-CLOSURE.md`。

## 方案索引（SP33–SP70 已压缩）

> W8：正文在 `.opencode/backups/plan.md.w8-20261030-015025` / `.trim-*` 与 `process.md`；
> 核心教训已提炼进 `memory.md`，这里只留定位标题。

- SP33–SP76（2026-10-29…10-31）：六轮双审闭环、SM4 三平台内核接线、TLS1.0-1.2
  与 Ed448/P-521/PSK 补全、行号漂移守卫与 C9 收口、BLAKE2 AVX2 回退。
- SP77–SP84 / SP86 / SP87 / SP90（2026-10-31）：X25519 5x51 域算术 3.23x + 修回自己引入的
  安全回归｜审计甲第三轮补 A3 独立红证并盖章（修静默断连不发 alert）｜DER 长度非最小编码两处
  副本分别红证｜X448 goldilocks 收益 1.14x 不合并｜四大目标逐条验收（build/ACCEPTANCE.md）｜
  TLS1.3 AES-CCM 补上一条从未验证的「环境不支持」断言｜TLS1.2+CBC 的 D-259 第二病例｜TLS1.2
  客户端 EdDSA CertificateVerify 把「假协议限制」变成真实现｜SLH-DSA SHAKE「有内核不启用」｜
  ARM SVE SHA-256 半边定案不接线。
- SP91/SP92/SP93：M1/M2/M3c/M4 让对应测试转红、M5 证明 tier 不影响字节。
- SP98–SP101：SHA-512 在 s390x/RISC-V「硬件在、分派没开」（D-286/287/288）｜BLAKE2 AVX2
  真修法实施与回滚（D-290/291）｜TLS 1.2 PSK（RFC 4279/5489）｜TLS 1.3 SM4 套件（RFC 8998，
  `tls13_suite_hash()` 认 0x00C6/0x00C7 → SM3）。报告 build/TLS12-PSK.md、build/TLS13-SM4.md。
- SP103：`scripts/isa-dead-kernel.py` + CTest `isa_dead_kernel_gate`；唯一真缺口是 RISC-V
  `aead_riscv_zkn_sm4_expand_key()` 零调用者，经 `aead_sm4_expand_key_auto()` 接线。
  qemu-riscv64 12/12、变异 3 红、八腿 C0 0/0；未验证 RISC-V 真机性能。
  报告 build/SP103-DEAD-KERNEL.md，教训 discover D-293a/b/c。
- SP197：SM4 单块 128-bit vprold 路径（CBC 链 19.827→16.123 cpb、CCM
  21.400→18.206，均优于 OpenSSL），派发计数测试 + 5/5 变异；报告
  build/SP197-SM4-BLOCK-VPROLD.md。
- SP198：ML-KEM AVX2 eta=2 CBD（768 −15.2%/−14.7%/−12.7%），差分 0 mismatch + 派发计数 + 3/3 变异；build/SP198-MLKEM-AVX2-CBD.md，D-437。
- SP199：ML-KEM x4 批量 SampleNTT（SHAKE128 x4；768 keygen −10.4%、1024 keygen −13.8%、1024 encaps −11.8%）；build/SP199-MLKEM-X4-SAMPLING.md，D-438。
- SP200：ML-KEM NTT basemul AVX2 Montgomery 内核（3.2x 内核；端到端 −8~−16%）；build/SP200-MLKEM-AVX2-BASEMUL.md，D-439。
- SP201：PQ sponge 8 字节 lane 吸收/挤出（x4 挤出 −39%；端到端 −10~−21%）；build/SP201-PQ-SPONGE-WORDS.md，D-440/441。
- SP203：ML-KEM AVX2 rejection sampler（12B→8 候选，pshufb 压缩；768 −7.3/−7.8/−6.4%；16/16 绿、3/3 变异、ASan rc=0、121/121 与 120/120）；build/SP203-MLKEM-AVX2-REJECT-SAMPLE.md，D-443/444。SP202 无分支改造为负结果已回退（D-442）。
- SP204：ML-KEM x4 SampleNTT 批量 4→3 块（直方图证明 99.344% 只需 3 块；不足走标量回退）；768 −6.5/−8.9/−7.1%、1024 −10.1/−8.7/−6.2%；18/18 绿、3/3 变异、ASan rc=0、121/121 与 120/120；build/SP204-MLKEM-X4-BLOCKS.md，D-446。x8 zmm 每状态快 1.47x 但需 8 流批量，留作候选。
- SP205：Keccak x4 改用 AVX-512VL 编译（同源码 32 ymm，去溢出 1080→585 cyc 1.85x）；端到端 1024 keygen −16.0%、768 −12.0/−12.1/−8.6%、512 −11.8/−2.4/−1.8%；9/9+18/18 绿、3/3 变异、ASan rc=0、交叉 7/7、门禁 PASS；build/SP205-PQ-KECCAK-AVX512VL.md，D-447。
- SP206：ML-KEM ByteEncode/ByteDecode 按字打包（d=12/11/10/5/4 全覆盖，编码 5.2~11x）；端到端 1024 −12.1/−9.3/−11.7%、768 −11.3/−9.7/−11.6%、512 −9.0/−7.7/−9.5%；19/19 绿、变异 5/5、ASan rc=0、121/121 与 120/120、门禁 PASS；build/SP206-MLKEM-BITPACK-WORDS.md，D-448。
- SP207：ML-KEM 去掉重复劳动（decaps 直接读 dk 里的 H(ek)、PRF 按 eta 批量、尾部 padded 批；`live` 通道数避免死通道跑 CBD）；端到端 512 −0.4/−7.8/−15.9%、768 −3.3/−9.0/−22.2%、1024 −1.5/−11.3/−20.4%；21/21 绿、变异 5/5、ASan rc=0、121/121 与 120/120、门禁 PASS；build/SP207-MLKEM-REDUNDANT-WORK.md，D-449。
- SP208：单状态 Keccak 两个优化均被实测否决（theta 融合 558.6 vs 560.0；rorx 1.012x/0.995x），无源码改动，11% 差距未闭合（需汇编）；build/SP208-KECCAK-SINGLE-STATE-NEGATIVE.md，D-450。
- SP209：`aead_secure_zero` 改 16 字节 volatile 存储（512B 1.58x、64B 2.55x）；ML-KEM 九项 −0.8~−3.4%、小消息 OCB −18~−24%、GCM len=16 −9.1%；变异 3/3、C0 0/0/0、121/121 与 120/120、ASan rc=0、门禁 PASS；build/SP209-SECURE-ZERO-128BIT.md，D-451。
- SP210：SHA-512 只加每文件 `-fschedule-insns`（GNU）；SHA-512 家族 −1.7~−3.5%（三个对照行 ±0.7%）；T1 重结合实测无收益已回退；变异 3/3、C0 0/0/0、121/121 与 120/120、ASan rc=0、门禁 PASS；build/SP210-SHA512-SCHEDULE.md。（SP211 已撤回其"指纹盲区"说法，见下条。）
- SP211：撤回 D-452——门禁身份校验是两段（源码指纹 + `measured binary` 摘要，`check_binaries` 复核）；红/绿实测"只关标志"→ FAIL 指出 bench_digest `75a87522…`→`a54f9a55…`，恢复后 PASS 且重建摘要完全一致；D-453；build/SP211-GATE-IDENTITY.md。
- SP212：`sha3_bmi.c` 每文件选项 `-mbmi` → `-mbmi -funroll-loops`（源码零改动）；交替 12 轮 A/B：SHA3-224 −8.96%、SHA3-256 −6.98%、SHA3-512 −5.99%、SHAKE −4.2~5.8%，对照行 ±1.35%；对象 hash 去重否定 rename 族；变异 3/3 红后绿；121/121 与 120/120；build/SP212-BMI-SHA3.md，D-454。（其"门禁未受影响"的说法已在 SP213 就地撤回。）
- SP213：编译标志门禁 `verify-isa-flags.sh` 只认 `-m*`、15 个 x86 分支覆盖 7 个、`sp4` 五架构零覆盖，且 `done < <(flags_for…)` 使抽取失败 fail-open ⇒ SP210/SP212 两个 `-f` 选项零覆盖；改为基线差分 + 全分支精确期望 + fail-closed + 六个跨架构 configure 段（43 断言/8 目标）；R1 三变异旧 PASS/新 FAIL(3)、R2 fail-open、R3 无 case dummy 三红证，恢复后 sha256 一致；GNU 与 Clang 均 PASS，两树 121/121、120/120；一轮独立复核 6 项已闭环；build/SP213-FLAG-GATE-COVERAGE.md，D-455/D-456。
- SP214：共享库此前不在门禁内（`flags_for` 跳过 `aead_shared.dir`，而全部测试只链静态库）；加 static/shared 每文件 parity + 绝对选项 parity（剥离 `-fPIC/-fvisibility=hidden`）与"共享目标消失即 FAIL"；红证 `target_compile_options(aead …)` 下 17 条 parity 失败（如实注明旧门禁亦红）；两树 121/121、120/120；build/SP214-SHARED-OPTION-PARITY.md，D-457。
- SP215：七平台交叉复验 7/7（0 error、215-220 个测试二进制）+ Keccak 置换重测（BMI 中位 493 ticks/perm，端到端隐含 559/543）⇒ 旧"吸收免费"结论反转、剩余 6% 需汇编且与 R1 纯 C99 冲突，方向按证据关闭；地板不下调，仅更新来源文本；build/SP215-216-CROSS-AND-FLOOR-TEXT.md，D-459。
- SP216：sm4-ctr 地板比实测高 0.67% 时消费者报 UNSOURCED 红门禁（源文本缺 `Reproduce`）；补复现指令 + 生产者自测新不变量"声称设计点必须点名复现"（49→56 项），blake2b 观察型地板加防误标说明；红证删 Reproduce 即 `FAIL reproducible sm4-ctr`；gate SUMMARY PASS、消费者 PASS、6 个 floor/perf CTest PASS；D-458。
- SP217：两个报告消费者都只按"两边都有/白名单状态"取值，行一消失就静默少保护一个原语（headroom：状态词一变 sm4-ctr 消失仍 PASS；relative：SKIP 行 cpb=n/a 被丢，baseline 8 个只比 7 个仍 PASS）；加"报告自述覆盖集 vs 解析集"对齐、`baseline\report` 非空即 FAIL；3+2 变异全红（含修正一个假测试），selftest 15/15 与 14/14，两树 121/121、120/120；build/SP217-CONSUMER-COVERAGE.md，D-460。
- SP218：riscv64/loongarch64/ppc64le/mips64 此前只建不跑（aarch64、s390x 才有模拟阶段）；新增 `scripts/qemu-cross-suite.sh`（读 toolchain 的 emulator，读不到 exit 3，默认排除 pq_slhdsa，7 用例自测、4 变异全红）并接入 build-all 阶段 11；实测 riscv64/ppc64le/loongarch64/mips64 各 98/98、aarch64 102/102，派发证据 `riscv-zkn isa_present=1 auto=1`、`ppc-sha isa_present=1 auto=0`（约定）、`s390x-kimd-sha512 auto=1`；build/SP218-QEMU-CROSS-SUITE.md，D-461。
- SP219：`build-all.sh --quick` 暴露 clang 阶段从未通过（原状缺陷，非回归）：`-Wunused-function`、`-Wsign-conversion`、6 文件缺末尾换行、16 处 `-Wcast-align`、rc2 3 处变量立即数；逐项最小修复（含按编译器分派的 `CAM_SLLI16`，因 GCC 头文件要 int、clang 要 unsigned）；测试侧 `SPILL_CEILING` 按编译器取值、`constant_time` 自比较改交替顺序消除 0.6% 顺序偏差；clang 构建 0/0、clang 树 121/121、两 gcc 树 121/121 与 120/120、门禁 SUMMARY PASS（负控 3/3）、变异 4/4 全红；build/SP219-CLANG-C0.md，D-462/D-463。
- SP220：ASan/UBSan 腿的 `doc_snippets` 恒失败（脚本裸 `gcc` 链接打过 sanitizer 的 `libaead.a`，缺链接期运行时 ⇒ `__asan_*` 未定义）；改为从 `build.ninja`/`flags.make` 继承 ABI 级标志（仅 `-fsanitize=`/`-fno-sanitize-recover=`），非 san 树命令行不变；首版 `$(grep)` 在 `set -e` 下让 release 树静默早退，已加 `|| true`；san 树 CTest Passed 14.9 s、release 8.8 s、两 gcc 树 121/121 与 120/120；变异=去掉继承 ⇒ exit 124 + 12 条 undefined reference，恢复后 rc=0；san 腿 118 项中 8 项批处理报 SIGHUP、逐个前台单跑全 100% ⇒ 117/117 + 1 跳过；build/SP220-SANITIZER-DOC-SNIPPETS.md，D-464/D-465。
- SP221：SP218 漏掉 arm32（工具链本来就带 `qemu-arm;-L;/usr/arm-linux-gnueabihf`，sysroot 在位，树内 184 个 ARM 目标含 `aes_ce/ghash_pmull/pq_mlkem_neon`）；补跑 `RESULT: PASS -- arm32: 99/99`，派发证据 `shani -> armce (auto=1)`、`avx2 -> soft`；`build-all.sh` 阶段 11 列表加入 arm32；`-m32` 原生轴经探测为 `processor='x86_64'`（架构宏与字长矛盾）⇒ 未支持配置，放弃并删除目录；build/SP221-ARM32-SUITE.md，D-466/D-467。
- SP222：以"磁盘构建树 × 有无 LastTest.log"清点，发现 10 棵从未执行（含 build-sve2、三棵硬件关闭变体、三棵单算法变体）；build-sve2 显式加 `-cpu max` 后重配，`RESULT: PASS -- sve2: 102/102`，SVE2 专项 7/7（含 `gate_agrees_with_auxv`、`hidden_gate_falls_back_to_neon`，后者用 `AEAD_SVE2_TEST_HIDE=1`）；变异"可用性恒真" → 两条门控用例双红，恢复后 sha256 一致；build/SP222-SVE2-SUITE.md，D-468。
- SP223：三棵能力变体树（rv-rvv-nocpu / rv-zkn-nocpu / la-lasx-nohw）重建 0/0、各 98/98；纠正语义——这些宏是"无探针时信任构建 ISA"（让内核在模拟下被执行），`sp4_kat` 六槽 `gate=1 d_best>=1 d_soft=0` 为记账证据；真正的能力缺失轴用 `-cpu rv64`（无 Zkn）→ `isa_present=0` → soft、无 SIGILL；变异"谎报 Zkn" → `Illegal instruction` rc=132，恢复后 rc=0；LASX 侧变异存活因 la464 的 gate 恒开（环境无可观测场景）；la132 连 smoke 都 SIGSEGV（qemu 模型问题）；更正 `loongarch64_lasx.c` 中被证伪的注释；build/SP223-CAPABILITY-VARIANTS.md，D-469/D-470/D-471（注释改动也破指纹，需重生成报告；10 棵树已验证恢复）。
- SP224：清空剩余 6 棵 NEVER-RUN 树——`build-ssl3-aarch64` 102/102、`build-rv-sha`（0 个 .o，全量构建）98/98、`build-sha-ppc64le`（power8）98/98、`build-sha-s390x` 98/98、`build-tls10` 121/121、`build-mut` 121/121；`grep -c NEVER-RUN` = **0**（清点共 32 行）；原生树被 `qemu-cross-suite.sh` 拒绝（无 emulator，exit 3）是 fail-closed 正确性证据；build/SP224-NEVER-RUN-TREES.md。
- SP225：`auto=0` 内核零覆盖——`ppc64le_sha.c` 轮常数变异后全部 ctest 仍绿，而同一 KAT 在 `AEAD_DIGEST_BACKEND=ppc-sha` 下必红；x86 的 `avx512`/`blake2-avx2`/`md5-avx2` 同盲区（`riscv-zkn` 因 auto=1 不受影响，变异时自动 KAT 即红）。修复：新增 `tests/digest/tier_probe.h` 共享 tier 映射，dispatch 测试改用之（11 个门控输出 diff 完全一致），KAT 新增 `digest_kat_forced_backend`，CMake 按架构注册 `digest_kat_<tier>` 并**运行整个 KAT**。三处变异红→绿（ppc/riscv/x86-avx512）；x86 gcc 与 clang 各 124/124、ppc64le 100/100、s390x 与 rv-sha 各 101（SIGHUP 集串行 12/12）；build/SP225-AUTO-ZERO-TIERS.md，D-472/D-473。
- SP226：AEAD 侧无 auto=0 盲区——探针链各树 `libaead.a`（用各树工具链编译器）后打印 `aead_backend_best()`：x86=gfni、aarch64/arm32=arm-ce、riscv64/ppc64le/s390x/mips64/loongarch64 各自硬件后端（compiled/avail 全 1/1），`aead_cpu_pick_best()` 顺序表覆盖全部后端 ⇒ 与 digest 侧不同，无需强制用例（否定结果，已取证）。另修一处与实测相反的注释：`aead_digest_internal.h` 称 `MD5_AVX2`"Nothing selects this id today"，而自动派发实测 `MD5 -> md5-avx2` 且 `digest_auto_selection_liveness` 断言之（行为未改，只改被证伪的陈述）。同型怀疑 Camellia GFNI-512 与 IDEA 经核查均有覆盖，未误改。变异（`#if 0` 掉 md5-avx2 auto 分支）→ `digest_dispatch` FAIL rc=8、该用例 FAILED、`MD5 -> soft`；恢复 PASS。踩坑：`ctest -R` 查不存在的条目返回 **rc=0**（No tests were found）造成假绿 ⇒ D-474。build/SP226-AEAD-AUTO-BACKEND-AUDIT.md，D-474。
- SP227：独立门禁系统性校核——四个门禁脚本记录 hash 与实测全一致；`verify-isa-flags.sh` PASS、`check-doc-snippets.sh` 11/9/0、`perf-floor-gate --selftest` 56/56、`qemu-cross-suite --selftest` 7/7、`backend-gate-selftest`/`qemu-refused-selftest` PASS、`check-missing` 0、`digest-ship-check` PASS（11 TU 0/0）；`qemu-sigill-selftest` 是演示脚本（exit=0，第 3 段 FAIL 是 verifier 正确识别注入的 AES 探针，非缺陷）。另清出 9 个脚本把临时目录写在 WSL `/tmp` 的 AGENTS.md 硬约束违规，全部改到 `"$ROOT/.opencode/tmp/"` 并补 `ROOT`/`mkdir -p`；`bash -n` 10/10，重跑结论不变。变异：`check-missing` 注入声明未定义的 API → `missing count: 1` 并点名，还原后 0。build/SP227-GATE-INTEGRITY-AND-TMP-CLEANUP.md，D-475。
- SP228：s390x KIMD-SHA512 内核取证（关闭 SP225/SP226 遗留项）——变异 A 把 `s390x_cpacf.c` 的 KIMD 块长 `nblocks*128u` 改 `nblocks*64u` → qemu 二进制 **SIGILL rc=132**、ctest **rc=8**（崩溃点 `digest_sha2_fips180`）⇒ 内核确被执行；变异 B 在 KIMD 调用后加 `state[0]^=1u`（静默污染）→ 二进制 rc=1 且精确点名 `digest_sha2_fips180(4)`/`digest_sha2_long_message(4)`/`digest_million_a(1)`，ctest rc=8 `digest_kat_s390x-kimd-sha512 Failed` ⇒ 正确性确被检查。两次均逐字节还原（sha256 `fe1a924d…`），还原后 `build-sha-s390x` `ctest -R digest` **26/26**。build/SP228-S390X-KIMD-MUTATION.md。
- SP229：Debug 构建长期红色（三处缺陷）——① `build-ssl3-debug` 重建即失败：`rc2_body.inc:194-195` 的 `-Wsign-conversion` 实为 **GCC 13 自带 `<avx512fintrin.h>` 伪告警**（`__mmask16 __mask = 0xFFFF`），最小复现证明 -O0 warn、-O1/O2/O3 clean；修法是仅对两个含 rc2_body.inc 的 TU 在 **Debug** 构建追加 `-Wno-sign-conversion`。② 顺带发现 `set_source_files_properties(COMPILE_OPTIONS)` 是**替换**而非追加——第一版修复把 `-mavx512f` 抹掉并爆出 35 条 psabi/mismatch 错误，且既有 SP4 抑制块有同样潜伏陷阱；新增 `aead_append_file_option()` 供两处共用，`verify-isa-flags.sh` 重跑 PASS。③ Debug 即使编过也红：`gcm_fused_spills` 断言优化后对象的 300..800 条 zmm 指令与 ≤63 spill（-O0 实测 1369/912），`bench_basis` 断言 `ratio<1.0`；两处加 `#if defined(__OPTIMIZE__)` 守卫。验证：ssl3-debug 124/124、c0-debug 121/121、deliver 124/124、wsl-release-native 124/124，7 棵 SP4 交叉树 0/0。变异（ceiling 63→1）：Release FAIL rc=8（断言有牙齿）、Debug PASS（守卫生效），恢复后双绿。build/SP229-DEBUG-BUILD-FIXES.md，D-477/D-478。**D-478 修正 D-464**：SIGHUP 批处理伪影的根因是**后台作业未脱离会话**（`nohup &` 不换会话，工具调用拆除会话时发 SIGHUP；失败集合随启动时刻漂移）——改用 `setsid nohup ... < /dev/null > log 2>&1 &` 后同树同节奏 2.5 分钟 **SIGHUP=0**。`build-ssl3-san`（Debug+ASAN）另有一项真实超时：`pq_slhdsa` 900 s 不够（复测 elapsed=901 s），已在 `tests/pq/CMakeLists.txt` 对 `AEAD_SANITIZE AND CMAKE_BUILD_TYPE STREQUAL "Debug"` 把预算提到 3600 s，Release+san 仍 900 s（重配后 `build-ssl3-san`=3600、`build-c0-san`=900）。
- SP230：五棵陈旧 Release 树重建并执行——`build-bench`（0 测试，纯 bench，构建 0/0）、`build-eddsa` **124/124**、`build-pq` **124/124**、`build-la-lasx` **99/99**、`build-irc-c0` **80/80**（后两棵用 `setsid` 启动，0 SIGHUP）。新增门禁 `scripts/check-tree-coverage.sh`（NOTESTS/GAP/PARTIAL/OK 四态 + `--selftest` 四夹具 + 清空 healthy 日志的变异），真实运行 **29 棵测试树 0 GAP**、16 PARTIAL。**重要发现 D-479**：`ctest -N`/`-R 单测`/`--rerun-failed` **都会覆盖 `Testing/Temporary/LastTest.log`**，只剩最后一次调用——这解释了多棵树 LastTest 时间戳变成同一分钟且为空；门禁改为读前备份、读后恢复。build/SP230-TREE-COVERAGE-GATE.md，D-479。
- SP231：端到端跑完 SP227 只做过语法核对的五个门禁——`install-consume.sh` **PASS**（config/version/头文件 42/42/消费者 2/2）、`install-consume-selftest.sh` **7 as expected, 0 unexpected**、`thread-safety.sh` **PASS**（4/4、halt_on_error=1、1001 插桩点、无 race）、`tls1011-interop.sh` **16/16**、`tls1011-extra-interop.sh` 修复后 **13/13**。**回归 D-480**：SP227 把该脚本工作目录搬到 `$ROOT/.opencode/tmp`（`/mnt/f` 是 Windows 挂载）后 `mkfifo` 报 "Operation not supported"；三处 FIFO 改**匿名管道**后全部重协商通过。build/SP231-GATE-E2E-RUN.md，D-480。
- SP232：清掉 SP227 漏掉的 `/tmp` 残留（`perf-floor-gate.sh`、`verify-s390x-gate.sh`、三个 `ed25519/*.sh`、`gen-kats.py`，共 6 文件），全部改到 `$ROOT/.opencode/tmp`；`perf-floor-gate --selftest` 仍 **56/56**，`bash -n` 通过，仓库内已无真实 `/tmp` 引用。端到端跑 8 个 TLS 门禁：6 个 EXIT=0（tls12/tls13/tls12-psk/tls12-resume/ssl3/test-tls-asio），**两个 FAIL 且是第 3 阶段死分支**——`tls-legacy-gate.sh` 与 `sp5-tls-gate.sh` 引用的`gen_legacy_oracle.py`/`gen_tls10_vectors.py`/`gen_oracle_vectors.py` **全仓库不存在**（D-481）。另修 `ed25519/*.sh` 默认构建目录指向文档目录 `$ROOT/build` 的失配（D-482），修后负控 EXIT=0 且真的抓到注入缺陷。build/SP232-TMP-AND-TLS-GATES.md，D-481/D-482。
- SP233：重写 **4 个**向量生成器恢复两个 TLS 门禁的第 3 阶段——`scripts/gen_tls10_vectors.py`、`scripts/gen_sp5_tls_vectors.py`（纯确定性，输出与提交头**逐字节相同**）、`scripts/gen_legacy_oracle.py`、`scripts/gen_oracle_vectors.py`（驱动 oracle 二进制）。两个门禁改从 `scripts/` 调用并加 fail-closed 预检。写前先用独立探针证明可复现（关键：`aead_tls10_prf()` 把 secret **切半**，MD5 用前一半、SHA-1 用后一半；exporter label 是 `tctp-data-v1`，带上下文插 2 字节大端长度）。变异 A（去切分）/B（改 label）各自让对应门禁 EXIT=1 `GATE FAIL: composition vectors are stale`，还原后双绿；两门禁默认路径 **GATE PASS EXIT=0**；build-deliver 124/124。build/SP233-GENERATORS-RESTORED.md，D-481 已闭环。
- SP234：`scripts/` 下 79 个脚本按 `build/` 证据清点——64 EVIDENCED、**15 NEVER-RUN**；其中真正的独立验证门禁是 `aead-mutation.sh`/`digest-mutation.sh`/`cross-arch-identity.sh`/`build-perf-usability.sh`/`test-async-usability.sh`，其余为辅助/生成器。**D-483**：SP232 的 `/tmp` 扫描漏了**裸 `mktemp`**，补出 8 处违规并全改到 `$ROOT/.opencode/tmp`（复扫仅剩 `perf-floor-gate.sh:646`，那处 `$dir` 在仓库内，非违规）。**D-484**：`digest-mutation.sh` 的 MD5 变异锚点指向早已被内联重构成的旋转表 → `anchor not unique (0)`；改锚 k=63 末轮、旋转变量 `21u→22u` 后 **PASS（5/5 红→绿）**。**D-485**：`aead-mutation.sh` 的 `gcm-fragment-fold` 红证缺失——`aead_gcm.c:626` 带尾消息要求 fused 前缀 ≥3584，而 `aead_fragment_consistency` 最长 1024 ⇒ fused 内核从未执行；扩 `g_lens` 到 3584/4096/8192 且 `FRAG_MAX` 1024→8192 后 **PASS（7/7 红→绿）**、build-deliver 124/124。build/SP234-NEVER-RUN-GATES.md，D-483/D-484/D-485。
- SP235：跑通余下三个从未执行的门禁——`build-perf-usability.sh` **EXIT=0**、`test-async-usability.sh` **EXIT=0（async-usability gate PASSED）**、`cross-arch-identity.sh` 修复后 **RESULT: PASS**（a64/armv7-max/armv7-cortex-a15 全 IDENTICAL）。**D-486**：后者的 `A32_LIB="build/arm32/libaead.a"` 指向**没有任何脚本会产出**的目录（`build-wsl.sh` 只支持 native|aarch64），改 `build-deliver-arm32/libaead.a`，并另建两棵缺失的 `build-wsl.sh` 树。**D-487**：变异测试第一次选 `sha256_soft.c` 是**无效变异**（x86 走 SHA-NI，该文件是死代码）；改用 `aead_ascon_internal.h` 轮常数 `0xf0→0xf1`（Ascon 无加速内核）→ 门禁 EXIT=1 三配置全 DIFFERS，还原 EXIT=0 全 IDENTICAL。build-deliver 124/124。build/SP235-REMAINING-GATES.md，D-486/D-487。
- SP236：`check-tree-coverage.sh` 接进 `build-all.sh` 阶段 13（默认开、`--quick` 也跑、`--no-tree-coverage` 可跳）——**接线即见效**：首次完整跑时前 12 阶段全绿但工具超时，门禁立刻报 1 GAP 并 exit 1。另修矩阵四处：**D-488** `aead_openssl_diff` 原生 33.4 s、qemu 190–202 s 超 120 s 预算 → 加 SLOW 规则（删规则 7 格 TIMEOUT、恢复全 SLOW）；**D-489** `test_pq_simd` 绕过分发直调 AVX-512VL 内核 → 加 AVX2/VL 门控（变异删门控 → EXIT=132，还原全 0）；**D-490** 矩阵把源码当测试 → 加 ELF magic 过滤；**D-491** `test_aead_gcm` 把"无加速后端"当断言失败 → 改条件跳过。**D-492**（未闭环）`test_constant_time` 矩阵内偶发 FAIL（单元格每次不同，隔离 8/8 全过）——已加 flock 串行化缓解，彻底消除需定判定口径。build/SP236-TREE-GATE-AND-QEMU-MATRIX.md，D-488/D-489/D-490/D-491/D-492。
- SP237：清空 16 棵 PARTIAL 树——先备份全部 LastTest.log 到 `build/sp237-logs/`，再逐棵 `ctest -j4 --output-on-failure` 重跑完整套件，**16/16 EXIT=0、全部 `100% tests passed, 0 tests failed`**；门禁从 `16 partial` 变为 **`0 gap(s), 0 partial`** / `RESULT: PASS -- every configured tree has been executed in full`。变异：把 `build-eddsa` 的 LastTest.log 截断成 3 条 → 门禁正确报 `PARTIAL tests=124 recorded=3`，还原后回 0 partial（证明不是"全 0 才通过"）。build/SP237-PARTIAL-TREES-REEXECUTED.md。
- SP238：`tests/` 执行覆盖清点——扫 30 棵 `build*` 树、108 个 ELF 测试二进制、124 个注册 ctest 名，**注册测试从未执行数 = 0**（140 个测试名有执行记录）。3 个"从未被记录"的二进制均为**有意不注册**且本轮实跑通过：`test_aead_net`（ctest 名是 `net_echo`，需 `AEAD_BUILD_ASIO=ON`，asio 树 EXIT=0）、`test_easy`（bench 产物，333 checks 0 failures）、`test_pq_slhdsa_be`（s390x 大端替代探针，`qemu-s390x.expect` 明确 SKIP，原生 4/4 通过 4 s）。纠正两个口径陷阱：`build/` 只是文档目录必须扫 `build*`；二进制名 ≠ ctest 名（`net_echo`、`digest_gate_${_tier}` 变量引用）且必须用 ELF magic 过滤 `.c.o.d`。build/SP238-TEST-COVERAGE-SWEEP.md。
- SP239：`scripts/probes/` 与 floor-model 可执行性清点——**5/5 探针编译并运行通过**（sha3 BMI 504.28 ticks/perm 落在 SP215 记录的 491–538 带内；sm4-ctr-floor 9.58 cyc/block vs 模型 10.63，delta -9.9%；sm4-round-cost 16.6 周期/轮、sbox+L() 占 59%），**5/5 floor-model Python + x86_microbench 全部 EXIT=0**，`floor_model` ctest 1/1 Passed。现场复核 sha3 两个 floor 隐含 perm 成本 595.68/596.16（互差 0.08%，印证"共享同一设计点"）。踩坑：`sm4-round-cost-probe.c` 头部明确要求 `-mavx512vl`（否则 gcc 报 target specific option mismatch 且旧二进制静默运行，D-317 家族）。另分类 101 个非测试 ELF：45 个自有临时探针、56 个 CMake 正常产物。build/SP239-PROBES-AND-FLOOR-MODEL.md。
- SP240：PARTIAL 记录改为硬失败 + `local rc=$?` 状态捕获缺陷——树覆盖门禁原先对 PARTIAL 仍 rc=0/PASS（PASS 文本与事实不符），改为 PARTIAL 与 GAP 一样 exit 1，新增显式 `--warn-partial`（仅 gap=0 时生效，GAP 永不可豁免），每条路径都打印 `RESULT:` 判定行；`build-all.sh` 阶段 13 注释同步。自测补 `RESULT:` 判定断言 + partial-only 夹具（GAP 存在时 partial 分支不执行，变异会存活）。**变异 5/5 KILLED**（partial 改 PASS / warn 豁免 GAP / PARTIAL 计数被吞 / GAP 计数被吞 / OK 分支不可达），还原后 sha256 逐字节一致。**连带发现 `local rc=$?` 永远捕获 0**（`local` 内建自身状态为 0），共 10 处：`build-all.sh` run_stage 1 处、`tls12-interop.sh` 7 处、`tls13-interop.sh` 2 处、`tls12-resume-interop.sh` 1 处（`${PIPESTATUS[1]}` 同型）——后果是 TLS 互操作门禁的"握手失败"分支实际不可达；修复后 tls12 **68+14 全过**、tls13 **42 全过**。真树红/绿：截断记录 → `RESULT: FAIL` rc=1，重跑 124/124 → PASS rc=0。build/SP240-PARTIAL-HARD-FAIL-AND-RC-CAPTURE.md。
- SP241：`docs/` 可执行性审计——① 环境声明**全部正确**（含 MSVC 19.51.36257 @ `18\BuildTools`；我一度用 `command -v cl.exe` 误判失配并改文档，实为 2022\Enterprise 工具集张冠李戴，**已回退**，D-496 记为误报）；② 文档 8 条 `wsl …` 调用、6 个脚本、全部标志、8 个 `PERF_FLOOR_*` 常量（0 差异）、25 条日志索引（18 实体全在、7 通配符生产者经实跑确认）全部有效；③ **§9 性能表整体失真（重大）**：文档声称 Phase 10 算法比 OpenSSL 慢 1.6–15.8x，公平实测（上下文均在计时区外）为 **0.05–0.10x（更快）**，8 KiB/64 KiB 一致、fetch/legacy 两条 OpenSSL 路径一致；`AEAD_FORCE_BACKEND=soft` 复现旧口径（Camellia 19.9–21.2 / ARIA 68.4–68.6 / 3DES 138–143 cpb），`auto` latches gfni（1.01/0.61）；根因是**基准不命名它测量的后端**（两个 harness 均 0 处设置 `AEAD_FORCE_BACKEND`），用 2026-10-23 的 libaead.a 重跑同一探针复现旧表（3.55x/5.73x/12.27x slower）；旧 `bench_phase10.c` 还在计时区内新建 OpenSSL 上下文（两侧操作不对称）；文档 §9 已重写（新表 + 旧表标注 superseded + §9.1/9.2/9.3 同步）。④ 顺带修 `bench_ratio.sh` 死引用（`.opencode/tmp/b-full/libaead.a` 从未被任何脚本创建）并补陈旧二进制清理。变异：soft 口径使 Camellia 1.13→19.37 cpb（行为改变）、删陈旧二进制清理 → rc=1 且陈旧二进制未执行、删缺库守卫 → rc=1，还原 sha256 逐字节一致。build/SP241-DOCS-EXECUTABILITY-AUDIT.md。
- SP242：把"基准必须声明后端"从 §9 局部说明提升为 `docs/performance.md` §1.9 通用方法学条款（列头声明后端 + 复现命令可切换 + 跨分发器变更须注明版本或重测；点名"调公开入口且从不设 `AEAD_FORCE_BACKEND` 的基准无法满足"）；§7.2 补 digest 侧后端声明与 `AEAD_DIGEST_BACKEND=<tier>` 切换命令（已验证真实生效：SHA-256 auto 1.0521 vs soft 6.2588 cpb）；§5 digest 表补**实测**分发选择（MD5→md5-avx2、SHA-1/224/256→shani、SHA-384/512→avx2、SHA3/SHAKE→bmi、BLAKE2→soft）。**自我纠正**：最初按印象写成 SHA3→sha3_avx512、BLAKE2→blake2-avx2，与 `test_digest_dispatch` 实测不符，已更正。变异：把 §5 的 MD5 声明改为 `soft` → **KILLED**（与实测比对 CAUGHT），还原 sha256 逐字节一致；可证伪性前提已验证（数字确实随后端变化 5.9x）。build/SP242-BACKEND-DECLARATION-RULE.md。
- SP243：perf-floor-gate 报告补后端标签（§1.9 合规）——初判"已按 soft+各加速后端分别记录"，逐表核对发现 digest 行只标 `auto(norm)`，而 digest 分发器按算法选不同 tier（SHA-512→avx2、SHA3/SHAKE→bmi、BLAKE2b→soft）且有三个 auto=0 tier，故 `auto` 未说明测的是哪条路径（§1.9 禁止的形态）。新增 `digest_tier_from_dispatch_log()` 从门禁本就运行的 `test_digest_dispatch` 日志读取 tier，行标签改为 `<tier>(norm)`；日志缺失时回退 `auto(norm)`（诚实说明未验证）。两个实现陷阱已纠正：① ctest `-V` 输出带行号前缀（`75: dispatch: …`），按 `$1..$4` 取字段全落空；② printf 多参数只写第一行，致自测夹具缺行、三条断言两条跑空。**自测补强**：原有三个自测（classification/summary/coverage）全用合成输入、从不调用该函数，第一轮变异（丢弃 tier 输出）因此**存活**；新增 `run_tier_lookup_selftest()` 后用真实函数驱动带行号前缀的夹具，变异转为 **KILLED**。`perf-floor-gate --selftest` ALL PASS（56/56 + 5 项 tier 断言），完整门禁 SUMMARY: PASS。build/SP243-FLOOR-GATE-BACKEND-LABELS.md。
- SP244：门禁不再把目标树跑成 PARTIAL——`perf-floor-gate.sh` 自身在目标树里跑 `ctest -N` 与多次 `ctest -R`，每次都覆盖 LastTest.log（D-479），于是每次跑门禁都让自己刚跑的树变 PARTIAL（SP240 已定为硬失败）。修法：新增 `run_ctest_preserving()` 包装（备份→tee→恢复），门禁内 ctest 调用点从 3 处收为 **1 处**，`--verbose` 分支无法绕过保存。**关键决定**：分散在三个调用点各写备份/恢复时，变异（删掉这些调用）在五个自测下**全绿存活**——自测只测辅助函数、从不验证它们被调用；收进包装函数后性质变成"一个函数的性质"，自测改用 stub ctest 端到端驱动，变异 **KILLED**。两个实现陷阱已纠正：① 包装函数一度只写日志不传 stdout，使 `AVAILABLE_TESTS` 管道读到空 ⇒ 10 suite 全 SKIP、门禁 FAIL（改 tee）；② verbose 分支一度在包装内 `>/dev/null` 丢 stdout（改把判断移到调用点）。自测新增 `run_lasttest_preservation_selftest()`（4 项断言）。端到端：BEFORE/AFTER 均 recorded=124、sha256 逐字节一致；门禁 SUMMARY: PASS（10/3/8），树覆盖 0 gap / 0 partial。build/SP244-GATE-LASTTEST-PRESERVATION.md。
- SP245：交叉套件的"文档化排除"与 PARTIAL 判定对齐——① 核查 `qemu-cross-suite.sh`：对每架构只跑一次完整 ctest，`CTEST_ARGS` 仅 3 个构造点（-j/-E/--timeout/--output-on-failure），**无 -N/-R** ⇒ 结构性不产生 PARTIAL；② 但它暴露 PARTIAL 判定的盲区：套件默认排除 `pq_slhdsa`（SLH-DSA 签名约 1e9 周期，qemu-user 下跑不完），记录比注册数各少一条，门禁无法区分"被排除"与"被漏跑"。修法：`qemu-cross-suite.sh` 写 `$BUILD/Testing/Temporary/excluded-tests.txt`；`check-tree-coverage.sh` 改**按名字比对**（注册名集合 − 记录名集合 = shortfall，shortfall 中每个名字都须在排除清单内才算完整，否则 PARTIAL + `unexplained-missing=N`）。按名字而非计数相减是关键——后者会让写错的清单凭空放宽判定。**变异 2/2 KILLED**：忽略清单 → rc=1 三树全 PARTIAL；清单写入已跑测试 → rc=1（不能当借口）；还原 sha256 逐字节一致。**取证自伤（第三次踩 D-479）**：用 `ctest -N` 清点注册数覆盖了交叉树日志，已逐棵重跑恢复。build/SP245-DOCUMENTED-EXCLUSIONS.md。
- SP246：覆盖门禁 glob 盲区——`check-tree-coverage.sh` 的 glob 只覆盖 `build-<name>` 与 `build/wsl-<name>`，而六棵树位于 **`build/<name>`**（async-usability / sp5-tls / sp5b-asio / sp5b-asio-off / tls-legacy-fix / tsan），全部已配置已执行却从未被检查。扩为 `build-*/` 与 `build/*/` 后门禁立即报 6 GAP（顺带修掉原 glob 无尾斜杠会匹配文件的缺陷）。另四个跑子集的门禁（sp5-tls-gate / tls-legacy-gate / test-async-usability / test-tls-asio）各写 `excluded-tests.txt`，复用 SP245 按名字比对。结果：**36 棵测试树 0 gap / 0 partial / PASS**。**自测补强**：排除逻辑原零覆盖，两个变异全绿存活；新增三条断言后 **2/2 KILLED**。**夹具缺陷修正**：`add_test(NAME t1 ...)` 被 ctest 当作名字 `NAME`，改 `add_test(t1 ...)`。**取证自伤（D-508 第三次）**：清点注册数再用 `ctest -N` 清空了三棵交叉树日志，已逐棵重跑恢复。build/SP246-COVERAGE-GLOB-BLINDSPOT.md。
- SP247：覆盖门禁对账——按门禁 glob 枚举候选树 40 棵，配置树 40 棵，**36 含测试 + 4 无测试（NOTESTS）= 40，无遗漏**。新发现 18 棵嵌套 `empty/build` fixture（`verify-isa-flags.sh:505-534` 配置空 src/，明确不构建不执行，每棵注册 115–118 测试、无 LastTest.log）此前不可见；glob 只匹配一层。修法：glob 补 `"${ROOT}"/build/*/build/` 与 `"${ROOT}"/build-*/empty/build/`（后者修正尾斜杠匹配不到 `build-fixture/empty/build` 的缺口），排除按目录名 `*/empty/build/`（意图而非深度）。自测新增 Mutation 4（独立 fixture 断言不报 GAP/PARTIAL 且 PASS）；**变异存活后修正断言**（按 basename 报 `build` 而非 `fixture`）→ **KILLED**。build/SP247-COVERAGE-RECONCILIATION.md。
- SP248：en/zh 文档代码块一致性——34 对文档逐块"仅代码"对比，发现**两处真实漂移**：① zh `aead_chacha20.zh.md:107` 类型名多一个 `a`（`aeada_chacha20_ctx`，真实为 `aead_chacha20_ctx`）；② en `aead_tls_handshake.en.md` 内联的里程碑常量过期（4 个 vs 头文件 7 个，缺 `C_HS/S_HS/C_AP/S_AP`）。其余 11 处差异均为合法翻译（注释/标点/刻意省略）。新增回归门禁 `scripts/check-doc-pair-consistency.py`（剥注释后比代码，白名单记录刻意差异）：**34 对 PASS**。自测三夹具（真树/拼写漂移/仅注释）+ 变异 2/2 KILLED。另尝试"文档符号存在性"自动核对，678→20 个假阳性全部人工判为误报（环境变量/内部符号/结构体名/头文件名），**不适合做自动门禁**。build/SP248-DOC-PAIR-CONSISTENCY.md。
- SP249：一致性门禁扩展到 `docs/` 顶层——清点：`docs/api/` 34 对 + `docs/` **1 对**（`README.en.md` ↔ `README.zh.md`）+ 根 0 对 = **35 对全 PASS**，新覆盖对零差异。`docs/` 另 4 个文档（PORTABILITY/build/perf-floor-gate/performance）无 en/zh 对照，不适用。门禁 `dirs` 增 `docs`，白名单键改相对 ROOT 路径（`docs/api/aead_tls_handshake`）。**一次"看似成功"的失败**：扩展后白名单键失配（`aead_tls_handshake` vs `api/aead_tls_handshake`），报假漂移——改用 `os.path.relpath(D, ROOT)` 修正。自测新增第 4 夹具（`docs/` 对漂移）；变异（删 `docs/` 目录）**KILLED**。build/SP249-DOC-PAIR-EXTENSION.md。
- SP250：文档命令真实性门禁——清点 README 与 `docs/*.md` 的命令：4 个脚本（`build-wsl.sh` / `check-cxx-matrix.sh` / `check-cxx-overhead.sh` / `check-doc-snippets.sh`）、1 个 `--test-dir`（`build/wsl-release-native`）、16 个 `--target`，**全部真实存在**。**一次"看似漂移"**：文档写 `build-wsl.sh release native`，一行式正则只匹配行首单词，漏掉 `case` 分支的 `debug|release)`，初判"脚本不接受 release"——实跑 `--help` 确认**接受**，是探针缺陷。新增 `scripts/check-doc-commands.py`（剥注释 + 脚本/目录/目标存在性）：**PASS**；探针缺陷修正（`--target` 跨行抓 `.`）。自测夹具含"注释掉的命令不点名"断言；变异 2/2 KILLED。build/SP250-DOC-COMMAND-REALITY.md。
- SP251：文档参数形式自动断言——新增 `scripts/check-doc-args.py`：解析每个脚本的 `case "$1"` 派发器（权威），提取 README/`docs/*.md` 中每条 `bash scripts/<name>.sh <args>`（同一行、剥注释），逐参数断言被接受；**值标志**（`--compiler`/`--jobs`/`--build-dir`/`--reps`）消费的下一 token 是值、不作参数检查。文档 6 种调用形式（`release native`、`release native --compiler clang`、`release aarch64`、无参 ×2、`--run`）全部接受：**PASS -- all 8 documented argument(s) accepted**。**三个探针缺陷**：`case` 正则要求 `esac` 行首（改 `\s*esac`）、调用参数跨行抓取（改 `[ \t]+`）、值标志重复消费（引入 `value_flags`）。**变异 A 首轮 SURVIVED**：门禁有第二条分支同样消费 token，变异**冗余**；删除冗余分支 + 强化自测（`--mode fast` 夹具）后 **KILLED**。build/SP251-DOC-ARG-ASSERTIONS.md。
- SP252：值合法性断言 + `--jobs` 快速失败——**发现 `--jobs` 的值从不校验**：`docs/build.md:48` 描述 `--jobs N` 为 "parallel build width"，但脚本把 `JOBS` 原样传给 `cmake --parallel`，`--jobs notanumber` 先完整 configure 再在 cmake 内部失败（错误不提 `--jobs`）。**修法**：`scripts/build-wsl.sh:65-72` 加快速失败守卫（非数字/0 → rc=2 点名 `--jobs`）。新增 `scripts/check-doc-values.py`：解析值变量的第二个 `case`（枚举）或数值守卫，检查文档中 `--flag value` 与 `--flag=value` 两种形式。**两个探针缺陷**：内联形式漏检（先 `split('=')` 再查表）、自测断言误匹配错误信息里的合法值列表（改查 FAIL 行数）。**变异 B 首轮 SURVIVED**：夹具内联值是合法的 `gcc`，改为非法 `bogus` 后 KILLED。build/SP252-DOC-VALUE-VALIDATION.md。
- SP253：`--reps` 静默兜底——**比 `--jobs` 更糟**：值从不校验，benchmark 用 `strtol` + `reps_i > 0 ? reps_i : 31` **静默兜底**，脚本打印 `median of notanumber` 实际跑 31 次（**假标签**）。`notanumber`/`0`/`-1` 全部静默用 31，连报错都没有。**修法**：`scripts/check-cxx-overhead.sh:32-40` 加快速失败守卫（非数字/0 → rc=2 点名 `--reps`，且**在 benchmark 运行前**生效）。实测 `--reps=3` 真的跑 3 次（值确实流到 benchmark）。**自测教训**：初版用夹具副本测守卫，变异删除真实脚本守卫**不影响副本**→ 变异不可见；改为**复制真实脚本文本**在副本上施加变异。**变异 KILLED**：删守卫后 `--reps notanumber` 不再被拒绝，先构建 benchmark。build/SP253-REPS-SILENT-FALLBACK.md。
- SP254：benchmark 参数解析健壮性——**发现三种失败模式**：`size=notanumber` 静默跑 **"0 bytes"** 再 `seal failed`；`size=-1` 被 `strtoul` 当成 `ULONG_MAX` → `std::length_error` **core dump**；`reps=notanumber` 静默兜底 31。**不是文档缺陷**（文档只写合法的 `65536 31`/`8192 31`），是 benchmark 自身接受崩溃性输入。**修法**：`tests/cxx/bench_cxx_overhead.cpp:122-150` 新增 `parse_positive()`（拒空串/前导 `-`/非数字后缀/0/多余参数），替换 `strtoul`/`strtol`；连带修 `%d`→`%lu`、`int r`→`std::size_t r`。**C0**：严格警告集零错误零警告；ctest（cxx）2/2 通过。**自测**：断言源码含守卫 + 严格编译 + 6 非法输入全 rc=2 点名 + 合法值 rc=0 + 无崩溃。**变异 2/2 KILLED**（删 `-` 守卫；恢复旧代码被编译断言抓住）。build/SP254-BENCH-ARGPARSE-CRASH.md。
- SP255：其他 benchmark 参数解析排查——扫全 20 个 benchmark，发现 `bench_digest`（`len`/`reps`）与 `bench_ed25519`（`iters`/`msg_len`）用 `strtoul(NULL)` 无校验。**实测比 SP254 更严重**：`bench_digest -1` → "out of memory"；`bench_ed25519 notanumber` → **iterations=0**（跑零次）；`bench_ed25519 -1` → **TIMEOUT（挂死）**；两者 `65536x` 都静默截断为 65536。**不是文档缺陷**（文档只写无参调用）。**修法**：两文件改严格解析（`end == argv[i]`/`*end != '\0'`/`v == 0`/`argv[i][0] == '-'`），错误信息点名参数。**C0**：零错误零警告；ctest digest+pubkey **38/38 通过**。**变异 A 首轮"看似 KILLED"**：被源码断言抓住但**行为未变**——`*end != '\0'` 才是拦 `65536x` 的那一项；改锚点后 **KILLED by 行为断言**。build/SP255-BENCH-ARGPARSE-SIBLINGS.md。
- SP256：`bench_common` 选项解析——**先排除误报**：`bench_x86 --reps 50` 无效，实为 `int main(void)` **根本不读 argv**（不是解析缺陷）。真正用 `bench_parse_opts` 的 `aead_perf_bench` 实测：`--reps 65536x` → **TIMEOUT 挂死**（尾随垃圾解析为 65536 轮）、`--reps notanumber`/`0` 静默用 3、`--warmup notanumber` 静默用 0、`--lengths 64x,128` 静默截断。**修法**：新增 `bench_parse_nonnegative(s,out,allow_zero)`（拒空串/前导 `-`/尾随垃圾），`--reps` 用 `allow_zero=0`、`--warmup` 用 `allow_zero=1`（0=无预热，测试在用）、`--lengths` 允许 0（默认列表第一项）。**两次过度严格纠正**：初版 `--warmup` 要求正整数 → **破坏 `bench_smoke` 测试**（ctest 变红）；初版 `--lengths` 拒 0 → 但 0 合法。判据：收紧校验前先查既有调用方。**变异 2/2 KILLED**：A（删尾随垃圾检查）→ **被 TIMEOUT 判定失败**；B（`--warmup` 跳过校验）→ 行为断言。build/SP256-BENCH-COMMON-OPTS.md。
- SP257：给 `--reps`/`--warmup`/`--lengths` 加上限——实测无上限时 `--reps 100000000` 与 `--lengths 1073741824`（1 GB）**都挂死**。**上限取值实测驱动**（两次太松纠正）：64 MiB/16 MiB 均 TIMEOUT>90 s，**4 MiB** 实测 56 s 采用；`--reps` 上限 **10000**（实测 1.1 s）；`--warmup` 上限 **5000 ms**（每行毫秒，16 行 × 60 s 弃用 60000）。修法：`bench_parse_bounded(s,out,allow_zero,max)`，错误信息带范围。实测超限全部 rc=2 带范围；at-limit 全部 rc=0；ctest bench 4/4 通过。**变异 2/2 KILLED**（移除 `--reps`/`--lengths` 上限）——**都被"挂死检测"抓住**（SP256 D-530 判据）。build/SP257-BENCH-BOUNDS.md。
- SP258：`--reps`×`--lengths` 组合上限——**单项上限挡不住组合爆炸**：`--reps 10000 --lengths 4194304` 两项都在 SP257 上限内，实测 **TIMEOUT>120 s**；`--reps 10000 --lengths 1048576` **TIMEOUT>60 s**。**组合上限实测驱动**（一次太松纠正）：10000×1 MiB=10^10 太松（仍挂死），**1000×1 MiB=10^9** 采用（实测 ~65-110 s）。修法：选项解析**结束后**算 `reps × longest_length`，超限 rc=2 点名两个值。实测超限 4 例全部 rc=2；默认/`10000×64`/`3×4 MiB` 全部 rc=0；ctest bench 4/4。**变异 2/2 KILLED**（移除组合检查；上限提高 100×）——都被挂死检测抓住。**四层递进**：格式（SP254/255）→ 单项量级（SP257）→ 组合量级（SP258）。build/SP258-BENCH-WORK-LIMIT.md。
- SP259：内联宏值门禁 + 未使用公共宏报告——新增 `check-doc-macro-values.py`（文档内联的 `#define` 值必须与头文件一致）：**142 个全部一致**，证明 SP248 漂移 2 的修复经受住时间检验。新增 `check-doc-macro-usage.py`（报告"定义了但无处使用"的公共宏）：**10 个**（`AEAD_HKDF_MAX_OUT_BYTES`、`AEAD_POLY1305_KEY_BYTES` 等）——**报告而非失败**（可能是有意的 API 面）。**三处探针缺陷**（都是过度报告）：`AEAD_` 前缀匹配全部 364 个宏；头文件卫哨（`_H`）被当作缺失成员；跨头文件分组（`AEAD_STREAM_CTX_*` vs `AEAD_STREAM_ALIGN` 不同概念）。修正后 8 处误报 → **0 真实漂移**。**变异 2/2 KILLED**（B 首轮 SURVIVED：注释放错侧，修正后 KILLED）。build/SP259-INLINE-MACRO-VALUES.md。
- SP260：处置 10 个未使用公共宏——逐一审查上下文与**同 header 兄弟宏使用率**（80%-100% 被使用），判定**全部是有意的 API 面**（RFC 8439/5869/8446 常量、上下文对齐、结构体填充），**不删除**。处置：`check-doc-macro-usage.py` 加 **`WHITELIST`（每条带理由）+ 自检**（条目必须仍存在且仍未使用——宏消失/获得调用者即 FAIL）。**一个探针缺陷**：脚本扫到自身 WHITELIST → 报"10 个全部已被使用"；用 `__file__` 排除自身修正。**另一处**：有未白名单的宏时措辞仍说 "all whitelisted"——改为区分两种 PASS。**变异 2/2 KILLED**（禁用自检；移除自身排除）。build/SP260-UNUSED-MACRO-WHITELIST.md。
- SP261：文档内联**函数签名**与头文件一致性——清点 529 个头文件声明名、424 个文档内联声明名，**420/420 匹配**（4 个"缺失"是 `docs/superpowers/specs/` 的 C++ Asio 方法，非公共 API）。签名比对发现**真实漂移**：`aead_rsa_v15_encrypt_seed` **缺 `seed_len`**（6 vs 7 参数，调用方按文档写会参数错位）、`aead_ecc_point_compress/decompress` 各少一个参数、`aead_rsa_{priv,pub}_{to,from}_{der,pem}` 8 个缺 `format` 参数名、`aead_dsa_k_rfc6979` 缺 `k_cap`、`aead_tls_ext_builder_init` 返回类型错（`aead_status` vs `void`）。**五个探针缺陷**（参数名剥离过粗、数组衰减顺序错误、宏值未归一、`...` 缩写误报、zh 未检查）。新增门禁 `scripts/check-doc-signatures.py`（参数名剥离 + 数组衰减优先 + 宏值归一 + `...` 跳过计数）：**0 漂移**。**变异 3/3 KILLED**（禁用数组衰减；忽略返回类型；不检查 zh）。build/SP261-DOC-SIGNATURES.md。
- SP262：文档内联**结构体定义**与头文件一致性——头文件 57 个、文档内联 18 个，**0 个名字缺失、0 处字段漂移、en/zh 18/18 对称**（初版 3 处"不匹配"全是文档注释，剥注释后归零）。新增门禁 `scripts/check-doc-structs.py`（名字存在性 + 字段列表一致 + en/zh 对称）：**PASS 18/18**。**一个门禁陷阱**：初版只扫 `docs/api/` 而 `aead_key` 在 `docs/PORTABILITY.md`，实跑报 "0 checked" 且 PASS（空集通过）——改 `os.walk(docs)` 递归修正。**自测缺陷修正（关键）**：初版 zh 总滞后 en，field/name/asym 三个检查**从不在同一用例独立触发**，变异 A/B/C 首轮全部 SURVIVED；改为**每用例断言精确失败计数**后 4/4 KILLED（另：变异 C 初轮以 IndexError 崩溃冒充击杀，加"计数行必须存在"守卫修正）。build/SP262-DOC-STRUCTS.md。
- SP263：文档内联**枚举定义**与头文件一致性——头文件 27 个、文档内联 3 个，**0 个名字缺失、0 处成员漂移**（初版 2 处"不匹配"都在 `docs/superpowers/specs/` 设计文档，非 API）。新增门禁 `scripts/check-doc-enums.py`：名字存在性 + **成员名集合一致（顺序不敏感）** + **显式/隐式值等价解析** + en/zh 对称（`DEFERRED` 豁免 zh 刻意省略的 `aead_tls_hs_state`，与 SP248 白名单同源）：**PASS 3/3**。**变异 5/5 KILLED**（A 禁成员名、B 禁成员值、C 禁名字存在、D 禁对称、E 禁隐式值解析）。**一处变异陷阱**：变异 C 让门禁 KeyError 崩溃，加 `assert_reported` 守卫后以"门禁崩溃而非报告"断言 KILLED（D-542 同族）。build/SP263-DOC-ENUMS.md。
- SP264：文档内联**普通 typedef 别名**与头文件一致性——头文件 17 个、文档内联 17 个（全部 `ctx_owner<...>` 别名），**0 个名字缺失、0 处底层类型漂移**。新增门禁 `scripts/check-doc-typedefs.py`（名字存在性 + 底层类型一致 + en/zh 对称）：**PASS 17/17**。**一个探针缺陷**：初版 `if '{' in blk: continue` 跳过含结构体的块，而 `ctx_owner` 别名与结构体**同块** → **0 个 typedef 被识别**（假阴性）；改为逐条匹配后 17 个全识别。**变异 4/4 KILLED**（A 禁类型比对、B 禁名字存在、C 禁对称、D 禁空白归一化）。build/SP264-DOC-TYPEDEFS.md。
- SP265：孤儿宏报告——**只存在于自身头文件的公共宏**（文档/src/tests/bench 全无）：初版 12 个 = SP260 白名单 10 个 + **2 个新发现**。**真实发现**：`AEAD_ROUND16/64` 是函数式宏（向上取整），位于 `aead_common.h` "Expanded key material sizes" 小节（**位置不当**），**全仓库零使用**（取整均内联计算）→ **删除**。**C0**：build-deliver 零错误、ctest **124/124**（`perf_floor_headroom` 首次红是陈旧测量记录，重跑 `perf-floor-gate.sh` 后 PASS，非回归）。新增门禁 `scripts/check-doc-orphans.py`（扫 src/tests/docs/bench，排除 guard 与 KNOWN 白名单）：**PASS**。**门禁互扫陷阱（D-536 复发）**：新门禁 KNOWN 表引用 SP260 白名单宏名 → SP260 门禁报"10 个全部已被使用"；修法=`all_text()` 双向排除对方。**变异 5/5 KILLED**（A 禁 src、B 禁 docs、C 禁 tests、D 忽略 KNOWN、E 禁 guard 排除）。build/SP265-ORPHAN-MACROS.md。
- SP266：函数式宏移位安全——头文件函数式宏 3 个（`AEAD_CCM_MAX_BYTES_FOR_L`、`AEAD_VERSION_MAKE`、`AEAD_STATIC_ASSERT`），均有文档。**真实缺陷**：`AEAD_CCM_MAX_BYTES_FOR_L(L)` 公式对 L=2..8 正确（实测匹配 RFC 3610），但 **L=0 → 移位 64、L=9 → 移位 -8，均为 C 未定义行为**；实测 gcc -O2 下 **L=9 静默返回 255**（调用方做缓冲区检查会严重低估）。**修法**：加范围守卫，越界折叠 `UINT64_MAX`（L=2..8 不变）。**C0**：build-deliver 零错误、ctest **124/124**（`perf_floor_headroom` 再次红是陈旧测量记录，重跑后 PASS）。新增门禁 `scripts/check-macro-shifts.py`（变量移位必须有范围守卫，先剥移位运算符再查比较符；常量移位不算）：**PASS**。**两处门禁缺陷**（`>>` 的 `>` 被当成守卫；`SHIFT` 正则只匹配变量移位使过滤成死代码）。**变异 4/4 KILLED**。build/SP266-MACRO-SHIFT-SAFETY.md。
- SP267：结构体字段注释**位置**一致性——57 个结构体、**208 个字段**（修正探针后；初版只识别 177），带注释 22 个，**游离注释行 0 个**。**一个探针缺陷**：FIELD 正则要求 `type\s+ptr`，而 `const char *name` 的 type 是**两个词** → 所有 `const char *` 字段被漏（少 31 个），且 5 个正常尾注释被误报为"游离"；修正后 0 游离。新增门禁 `scripts/check-doc-field-comments.py`（字段注释必须是**字段行尾注释**，游离即 FAIL；已文档化结构的未注释字段列为报告）：**PASS**。**一个被证伪的方向**：注释提到"别的字段概念"→ 3 处候选全是误报（注释描述取值含义），改用**位置不变量**。**变异 3/3 KILLED**（A 禁游离检测、B 正则丢 const 前缀、C 禁缺口报告）。build/SP267-FIELD-COMMENT-PLACEMENT.md。
- SP268：枚举成员注释**位置**一致性——27 个枚举、302 个成员；**独立注释行 10 个 = 7 个分组标题 + 3 个多行注释起始行，0 个真正漂移**。**一个被证伪的方向**（与 SP267 同型）："独立注释提到成员式标识符"→ 2 处候选全是误报（`SHA2`/`SHAKE` 是家族名，非成员名）；收紧为 `AEAD_[A-Z0-9_]{2,}` 后 0 漂移。新增门禁 `scripts/check-doc-enum-comments.py`（成员注释必须在**成员行**；不命名 `AEAD_*` 的独立注释=合法分组标题；多行起始行不计；命名成员的独立注释=漂移 FAIL）：**PASS**。**变异 3/3 KILLED**（A 禁漂移检测、B 正则丢尾注释、C 移除多行检查）。build/SP268-ENUM-COMMENT-PLACEMENT.md。
- SP269：API 声明注释覆盖——160 个 `AEAD_API` 声明；无头文件注释 29 个（多为家族式），**头文件与 docs 都无的 3 个**：`aead_hmac_clear`、`aead_tls13_schedule_master`、`aead_tls13_schedule_clear`。**根因**：docs 只文档化 SHA-256 专用变体，**通用族**（`aead_hmac_*`、`aead_tls13_schedule_*`）作为公共 API 却完全未文档化。**修法**：头文件加 3 处注释 + `docs/api/aead_kdf.{en,zh}.md` 各加两节（通用 HMAC、TLS 1.3 密钥调度，覆盖 10 个函数）。**C0**：build-deliver 零错误、ctest **124/124**。新增门禁 `scripts/check-doc-api-comments.py`（游离注释 FAIL；既无头文件注释又不在 docs 的声明 FAIL；家族式覆盖合法）：**PASS**。**一处被证伪的启发式**：覆盖回溯跳过 `#define`/typedef → 151 误报；回退到只回溯连续声明（32 候选）+ docs 覆盖过滤 → 3 真实缺口。**变异 3/3 KILLED**（A 禁游离检测、B 忽略 docs、C 回溯跳过 #define）。build/SP269-API-COMMENT-COVERAGE.md。
- SP270：内部 `static inline` 函数注释覆盖——`src/` 内部头文件 20 个，**无注释 14 个**（`aead_hdr_valid`、7 个字节序辅助、6 个 GFNI 向量包装器）。**一个探针缺陷**：初版只扫 `include/aead/`（0 个）——内部函数在 `src/`。**修法**：`src/core/aead_internal.h` 加 3 组注释 + 两个 `.inc` 各加注释。**C0**：build-deliver 零错误、ctest **124/124**。新增门禁 `scripts/check-internal-comments.py`（家族式覆盖；`#if`/`#endif` 不打断家族；typedef/#define 打断家族）：**PASS**。**自测修正**：初版用 `#define` 分割家族，但门禁有意跳过 `#` 行（与 SP269 的 C 变异同型）→ 改用 typedef 分割才真正触发。**变异 3/3 KILLED**（A 禁覆盖检测、B 预处理打断家族、C 丢 AEAD_INLINE 拼写）。build/SP270-INTERNAL-COMMENT-COVERAGE.md。
- SP271：`#` 指令分类——落地 D-562：两个门禁对 `#` 行处理相反（`check-internal-comments.py` 跳过所有 `#`；`check-doc-api-comments.py` 从不跳过），同规则曾致 SP269 **151 误报**。清点：紧邻内联函数的指令 `if`×1/`else`×1；紧邻 `AEAD_API` 声明的 `define`×1（当前无实际错误）。**统一规则**：条件编译（`#if`/`#ifdef`/`#ifndef`/`#else`/`#elif`/`#endif`）**延续**家族（包裹同族函数的架构特定体）；`#define`/`#include`/`#pragma`**打断**家族（section 边界，跳过会让远处注释看似覆盖本函数）。**自测新增用例 7**（`#define` 打断家族 → 未覆盖）。**变异 D KILLED**（所有 `#` 行都跳过的旧模糊规则）。build/SP271-DIRECTIVE-CLASSIFICATION.md。
- SP272：公共头文件自包含性门禁——33 个头，**三项全部通过**（C99 独立编译 / C++11 独立编译 / 双重包含安全）。新增门禁 `scripts/check-header-self-containment.sh`（每头写独立 TU，`-Werror` 编译——只靠 guard 不够，头必须拉入全部定义）：**PASS**。**两处门禁缺陷**（自测驱动）：① `cd "$(dirname "$0")/.."` 强制回到真树 → 夹具从未被测，加 `ROOT` 参数覆盖；② `-Iinclude` 相对 CWD 解析 → 改 `-I"$ROOT/include"`。**一处自测缺陷（关键）**：初版自测只打印输出、不检查退出码 → 变异 A/B 全部 SURVIVED；改 `expect()` 断言 PASS/FAIL + 具体检查名后 **2/2 KILLED**。**另一处**：`cpponly.h` 初版用 `void *` 返回（C++ 合法）→ 改隐式 `void*`→`int*` 转换才触发。build/SP272-HEADER-SELF-CONTAINMENT.md。
- SP273：文档/代码一致性门禁接入构建流程——17 个门禁**从未在构建中执行**（仅手工调用）。新增聚合脚本 `scripts/check-doc-gates.sh`（任一失败 → 聚合 exit 1）+ `build-all.sh` **第 14 阶段**注册 → `RESULT: PASS -- all 17 documentation/code gates passed`。**SP272 回归修正**：`check-header-self-containment.sh` 残留 `cd "$(dirname "$0")/.."` → 自测夹具从未被测，删除后夹具真正参与。**一处自测缺陷（关键）**：初版自测只打印输出、不检查退出码 → 变异 A/B/C 全部 SURVIVED；改断言四项（注册/PASS/失败传播/列表覆盖）后 **3/3 KILLED**。**一处变异缺陷**：变异 C 初版 `if false; then` 只抑制打印、`exit 1` 仍在块内 → 改替换整个失败分支为 `exit 0` 后才有效。build/SP273-DOC-GATES-REGISTRATION.md。
- SP274：`check-doc-commands.py` 的 `--target` 静默跳过——`known_targets()` 在树未配置时返回**空集**，调用方 `if targets and ...` 真值检查使条件恒假 → `--target` 检查被跳过（rc=0）。**修法**：`known_targets()` 返回 `(names, found)`，`found=False` 时**FAIL** 并点名缺失的树（`not checked: build tree build/wsl-release-native is not configured`）。真树仍 PASS，夹具 FAIL。**一处自测缺陷（关键）**：初版断言 `not checked: build tree` 前缀 → 变异 B（消息去树名）SURVIVED；收紧为完整路径后 **2/2 KILLED**。build/SP274-DOC-COMMANDS-TARGET-COVERAGE.md。
- SP275：`check-doc-args.py` 三处盲区——① 无 `case "$1"` 分发器 → 文档参数**静默接受**（NOTE accepted unverified，rc=0）；② `Usage:` 声明的参数从未验证（`Usage: [--keep]` 但分发器拒绝 → rc=0 PASS）；③ `case "${1:-}"` 形式不被识别（`\}` 必需）→ `check-cxx-matrix.sh` 误报。**真实缺陷**：`check-cxx-matrix.sh` 声明 `--keep` 却从不解析。**修法**：① 无分发器 → FAIL；② 新增 `usage_declared_args()` + Pass 1；③ 正则改 `\}` 可选 + 支持 `while` 循环分发器；④ 实现 `--keep` + 默认清空。**一处自测缺陷（关键）**：初版未覆盖 `${1:-}` 形式 → 变异 C SURVIVED；补第 6 项后 **3/3 KILLED**。build/SP275-DOC-ARGS-BLIND-SPOTS.md。
- SP276：`check-doc-values.py` 两处盲区——① `case "${1:-}"` 不被识别（正则 `\}` 必需，与 D-575 同型）→ `dollarbrace.sh --mode bogus` 未检测；② 无分发器脚本 → `value_validations` 返回空 dict → 静默通过（与 D-573 同型）→ `nodisp.sh --mode bogus` 未检测。**修法**：① 正则改 `\}` 可选 + 支持 `while` 循环分发器；② `main()` 前置检查——`validators` 为空且含 `--flag` → FAIL。**自测五项**：真树 PASS / `${1:-}` 非法值 FAIL / `while` 非法值 FAIL / 无分发器 FAIL / 合法值 PASS。**变异 3/3 KILLED**。build/SP276-DOC-VALUES-BLIND-SPOTS.md。
- SP277：`check-doc-macro-values.py` 幽灵宏盲区——文档内联头文件**不存在的宏名**（幽灵宏）→ `if name not in hdr: continue` **静默跳过**（与 D-571/D-573/D-577 同族）。**修法**：`name not in hdr` 时 FAIL 并打印 `<not defined in any public header>`，同时计入 `checked`（否则 `failures > checked`）。**一处自测缺陷（关键）**：初版断言 FAIL + 宏名 + `<not defined`，**未断言计数** → 变异 B（幽灵宏不计入 `checked`）SURVIVED；收紧为 `1 of 1 inlined macro` 后 **2/2 KILLED**。build/SP277-DOC-MACRO-VALUES-GHOST-MACRO.md。
- SP278：`check-doc-signatures.py` 幽灵函数名盲区——文档内联头文件**不存在的函数名**（幽灵函数）→ `if n not in hdr: continue` **静默跳过**（与 D-571/D-573/D-577/D-578 同族）。**直接修产生 79 误报**——`DECL` 正则匹配散文小写词（`modes`/`context`/`time`）。**修法**：① 新增 `code_blocks()` 只扫 fenced block；② 块内先 `strip_comments`（`DECL` 的 `ret` 组非贪婪，注释 `*/` 后声明会误匹配 `variant`）。真树 **0 误报**。**自测六项**：真树 PASS / 幽灵函数 FAIL / 错误签名 FAIL / 正确签名 PASS / 注释后声明不误报 / 散文忽略。**变异 3/3 KILLED**。build/SP278-DOC-SIGNATURES-GHOST-FUNCTION.md。
- SP279：白名单静默扩充与短成员名盲区——① `check-doc-pair-consistency.py` 的 whitelist **未验证**（可被静默扩充，加入不差异的块）→ 新增 `differing` 计算 + `extra = wl - differing` 验证；② `check-doc-enum-comments.py` 的 `MEMBERISH` 正则 `{2,}` 漏短成员名 （`AEAD_B`）→ 改 `+`。**两处自测缺陷（关键）**：初版 `printf 文件名 当内容 sed` 把**文件名**当内容 sed → 改 `sed ... "$FIX/gate.py"`；初版 `mut3` 基于已含 `{0}` 的 `mut2` 生成 → 改基于原始 `mut`。**变异 2/2 KILLED**。build/SP279-WHITELIST-VERIFICATION-AND-SHORT-MEMBER-NAMES.md。
- SP280：`check-doc-macro-usage.py` 白名单空 reason 盲区——`WHITELIST` 只验证"存在且未使用"，**不验证 reason 非空** → 空 reason 被静默接受（与 D-582 同族）。**修法**：新增 `if not reason or not reason.strip(): FAIL`。**一处自测缺陷（关键）**：初版夹具复制 `scripts/` → `all_text()` 扫到 `check-doc-macro-usage.py` → 9 个宏报"now USED"；改为**不复制 `scripts/`** 后正确。**变异 2/2 KILLED**。build/SP280-MACRO-USAGE-EMPTY-REASON.md。
- SP281：`check-doc-enums.py` DEFERRED 白名单盲区与不对称检查跳过——① `DEFERRED` 对已一致的枚举 → 静默接受（未验证）；② **结构性缺陷**：原代码 `if deferred_here:` 包裹整个不对称检查 → **无 DEFERRED 时完全不检查** `se != sz`。**修法**：`drop()` 无条件定义，`se == sz` / `se != sz` 两分支独立 + DEFERRED 验证。**一处自测缺陷（关键）**：初版第 5 项（无 DEFERRED 真实不对称）PASS——暴露了真实门禁缺陷。**变异 2/2 KILLED**。build/SP281-DOC-ENUMS-DEFERRED-VERIFICATION.md。
- SP282：`check-doc-field-comments.py` 的 `AEAD_ALIGN` 字段漏检——`FIELD` 正则要求字段**直接以类型开头**，但真树有 **19 个字段**是 `AEAD_ALIGN(...) uint8_t opaque[...]` 形式 → 注释检查与 `gaps` 报告**双双漏检**。**修法**：`FIELD` 正则新增可选前缀 `(?:AEAD_ALIGN\([^)]*\)\s*)?`。真树 `fields: 208 → 227`、`documented structs: 36 → 55`。**变异 2/2 KILLED**。build/SP282-FIELD-COMMENTS-AEAD-ALIGN-MISSED.md。
- SP283：`check-doc-api-comments.py` 多行声明漏检——`DECL` 用 `re.match`（行首）+ `[^;{]*`（单行内）→ **只匹配 160 个单行声明**，**386 个多行声明从未被检查**（与单行名完全不重叠）。修复尝试（已回退）：`DECL.finditer(text)` + `re.M` → `decl_total: 543`，但家族链回退逻辑在处理续行时反复出错（134~415 误报），且**暴露 31 个真实未文档化 API**（`in_docs=False`）。**决策**：回退门禁，下轮专项重设计家族链 + 补 31 个文档。build/SP283-API-COMMENTS-MULTILINE-MISSED.md。
- SP284：`check-doc-api-comments.py` 多行声明支持（重设计完成）——`DECL` 加 `re.M` + `finditer(text)` → `decl_total: 160 → 543`；`decl_lines` 集合记录声明全部行（含续行）整体跳过；回退扩展（空行不打断、`#define` 紧邻注释延续、`typedef`/`struct` 跳过）；Pass 1 新增多行 detached 检测。**真树 `undocumented: 0`**——SP283 的 31 个"未文档化"是**原门禁单行匹配的误报**（续行被误判）。**修文档**：`aead_kdf.h` 删除 450 空行（真实 detached）。**变异 3/3 KILLED**。build/SP284-API-COMMENTS-MULTILINE-REDESIGN.md。
- SP285：`check-doc-signatures.py` 的 `DECL` 漏检 `*` 紧邻函数名——`ret` 组与 `name` 组间是 `\s+`（要求空格），但 `AEAD_API const char *aead_foo(...)` 中 `*` 与 `aead_foo` 间**无空格** → **20 个声明漏检**（`aead_extra_name`/`aead_status_str` 等）。**修法**：新增 `DECL_STAR`（`ret` 以 `*` 结尾 + ` *` 分隔）与 `DECL` 并用。**一处自测缺陷**：初版用 `\s*`（`DECL` 直接改）→ **过度匹配**（`ret` 吞掉 `aead_gcm`，文档散文 `seal`/`open` 误报为幽灵函数）；改用 `DECL_STAR` 后正确。**变异 2/2 KILLED**。build/SP285-SIGNATURES-STAR-RETURN-MISSED.md。
- SP286：`check-internal-comments.py` 多行 inline 函数漏检 + 家族体跳过——`INLINE` 要求 `{` 在签名同一行，且门禁用 `INLINE.match(line)`（**逐行**）→ **56 个内部 inline 函数**（39 个 `{` 在下一行 + 17 个签名跨行）**从未被检查**（`total: 20` 而非 `76`）。**修法**：`INLINE` 非贪婪 + `finditer(text)` + `start_line` 映射。**修复后暴露 21 个真实未覆盖函数**。**第二处缺陷**：回退只跳过 inline 起始行，不跳过 **inline 函数体**——家族注释后的第一个函数体阻止后续成员被覆盖（SP271 规则的真实缺陷）。**修法**：回退新增函数体跳过（`body_extent()` 花括号匹配）+ 空行跳过。真树 `no covering comment: 0`。补 21 个注释。**变异 3/3 KILLED**。build/SP286-INTERNAL-COMMENTS-MULTILINE-AND-BODY-SKIP.md。
- SP287：`check-doc-enum-comments.py` 同行多成员漏检——`MEMBER` 正则 `^...$`（`re.M`）要求整行匹配一个成员，真树 `aead_pq_slhdsa_alg` **12 个成员**写在 6 行（每行 2 个）→ **漏检**（`members: 302` 而非 `314`）。对 drift 判定无害（12 个成员均无注释），但计数失真。**修法**：新增 `split_members(line)`（按注释外逗号分割），注释 part 回附前一成员（否则 55 个行尾注释误判 detached），纯注释 part 不重复计数。真树 `members: 314`、`drift: 0`。**变异 2/2 KILLED**。build/SP287-ENUM-COMMENTS-MULTI-MEMBER.md。
- SP288：`check-doc-field-comments.py` 的 `AEAD_ALIGN` 跨行匹配缺陷——`FIELD` 的 `(?:AEAD_ALIGN\([^)]*\)\s*)?` 中 `\s*` 含 `\n`，使 match **起始于 `AEAD_ALIGN` 行**而非字段行 → `field_comment_lines` 记录错误行号。**当前无害**（5 个 `AEAD_ALIGN` 字段均无注释），但**结构性缺陷**：未来加注释会误报 detached。**修法**：`\s*` → `[ \t]*`（不跨行）。真树 `fields: 227`、`detached: 0`、PASS。**变异 1/1 KILLED**。build/SP288-FIELD-COMMENTS-AEAD-ALIGN-LINE-NUMBER.md。
- SP289：`check-doc-enums.py` 的负值枚举崩溃缺陷——`resolve()` 的 `^(\d+)$` **拒绝负值** → `aead_status`（19 个负值成员）返回 `None` → 门禁存储 `hdr['aead_status'] = None`；若文档内联 → `set(None)` 抛 **TypeError 崩溃**。**当前无害**（无文档内联），但**结构性缺陷**。**修法**：`^(\d+)$` → `^(-?\d+)$`。真树 `resolve()` 返回 `None` 的枚举 **1 → 0**。**变异 1/1 KILLED**。build/SP289-DOC-ENUMS-NEGATIVE-VALUES.md。
- SP290：`check-doc-macro-values.py` 的多行宏值截断缺陷——`header_defines()` 的 `[^\n]+` **不合并续行** → `AEAD_VERSION_NUMBER`（值跨两行）只捕获 `\` → 若文档内联该宏 → **误报不匹配**。**当前无害**（无文档内联），但**结构性缺陷**。**修法**：新增 `join_continuations(txt)`（`\\\n[ \t]*` → ` `），应用于头文件文本与文档块值。真树 `AEAD_VERSION_NUMBER` 现捕获完整值；门禁 PASS。**变异 2/2 KILLED**。build/SP290-MACRO-VALUES-MULTILINE-CONTINUATION.md。
- SP291：修 D-608——`check-doc-macro-usage.py` 的 `all_text()` 漏扫 `examples/`（`SOURCE_DIRS` 未含）→ 仅在 `examples/` 使用的公共宏会被误报"未使用"。**修法**：`SOURCE_DIRS` 加 `examples`。真树仍 PASS。**变异 1/1 KILLED**。build/SP291-MACRO-USAGE-EXAMPLES-SCAN.md。
- SP292：`check-doc-args.py` 的 Usage 续行盲区 + `oracle-diff.sh` 真实缺陷——`usage_declared_args()` 只读 **Usage 首行** → **16 个脚本**的续行标志**从未被验证**。**修法**：读整个 Usage 块（首行 + `#` 续行）。真树效果：`checked: 17 → 93`。**修复后暴露真实缺陷**：`oracle-diff.sh` 的 Usage 声明 `--jobs 4` 但分发器无 `--jobs` 分支 → 从 Usage 删除。**一处实现陷阱**：续行检测误要求 `line[:1] in (' ', '\t')`，但续行以 `#` 开头 → 门禁返回空。**变异 1/1 KILLED**。build/SP292-DOC-ARGS-USAGE-CONTINUATION.md。
- SP293：`check-doc-pair-consistency.py` 的 `#` 注释剥离与 `docs/guide/` 漏扫——① `code_only()` 只剥离 `/* */`、`//`、`*` 行，**不剥离 `#` 注释**（CMake/shell 块）→ `# C++ (pulls in aead)` vs `# C++（自动带 aead）` 被视为代码差异；② `dirs` 只扫 `docs/api` 与 `docs`，**漏扫 `docs/guide/`**（6 对 en/zh）→ `docs/guide/quickstart` 的差异从未被检测。**修法**：`code_only()` 新增 `#` 剥离（`(^|\s)#[^\n]*$`）；`dirs` 增加 `docs/guide`。真树 `35 → 41` 对。**变异 2/2 KILLED**。build/SP293-PAIR-CONSISTENCY-HASH-COMMENTS-AND-GUIDE-SCAN.md。
- SP294：`check-doc-commands.py` 漏扫 `docs/guide/`——`documented_files()` 用 `os.listdir(docs)` 只取**顶层** `.md` → `docs/guide/`（4 个命令：`bench_digest` 目标 + `scripts/build-wsl.sh`）**从未被验证**。**当前无害**（4 个命令都真实），但**结构性缺陷**。**修法**：改为 `os.walk(docs)` 递归扫描。真树仍 PASS。**变异 1/1 KILLED**。build/SP294-DOC-COMMANDS-RECURSIVE-SCAN.md。
- SP295：`check-doc-enum-comments.py` 的多行注释续行误匹配——`split_members()` **逐行**调用且**无跨行注释状态** → 多行注释的续行（不以 `*` 开头，如 `BAR, BAZ */`）被当作成员行处理，`BAR` 误计为成员。**当前无害**（真树全部续行以 `*` 开头），但**结构性缺陷**。**修法**：新增 `in_comment` 跨行状态，进入未闭合 `/*` 块后跳过全部续行。真树 `members: 314`（不变）。**变异 1/1 KILLED**。build/SP295-ENUM-COMMENTS-MULTILINE-CONTINUATION.md。
- SP296：`check-doc-field-comments.py` 的 `gaps` 报告截断——`miss[:6]` 截断 → `aead_aead_params`（15 个字段全未注释）只显示前 6 个，读者**看不到完整缺失列表**。**修法**：`miss[:6]` → `miss`（全部打印）。真树显示全部 15 个字段。**变异 1/1 KILLED**。build/SP296-FIELD-COMMENTS-GAPS-TRUNCATION.md。
- SP297：`check-doc-macro-usage.py` 漏扫 `include/aead/`——`all_text()` 扫 `src/tests/bench/examples/docs/scripts`，**不扫 `include/aead/`** → 一个**仅在另一个公共头文件中使用**的宏会被误报"未使用"。**当前无害**（真树 0 个此类宏），但**结构性缺陷**。**修法**：扫描根增加 `include/aead`。真树仍 PASS。**变异 1/1 KILLED**。build/SP297-MACRO-USAGE-INCLUDE-SCAN.md。
- SP298：`check-doc-args.py` 的引号未剥离与 `docs/build/` 漏扫——① 参数捕获 `[^\s#`]+` **包含尾随引号**（如 `--clean'`）→ 单引号 shell 字符串中的命令被误判为参数被拒绝；② `documented_files()` 只扫 `README.md` 与 `docs/*.md` → `docs/build/`（7 个调用）与 `docs/guide/`（2 个调用）**从未被验证**。**修法**：参数 `a.strip('\'"')`；`documented_files()` 改 `os.walk`。真树 `93 → 102` 个参数、`4 → 8` 个脚本。**变异 2/2 KILLED**。build/SP298-DOC-ARGS-QUOTE-STRIP-AND-RECURSIVE-SCAN.md。
- SP299：`check-doc-values.py` 的三处缺陷——① 漏扫 `docs/build/` 与 `docs/guide/`（与 SP298 D-624 同族）；② `\b` 前缀阻止 `./` 匹配 + 引号未剥离（与 SP298 D-623 同族）；③ 数值守卫正则交替优先级错误——`\-le|\-ge|\-gt|\-lt` 分支**未锚定到变量** → 任何位置的 `-gt` （如 `while [ $# -gt 0 ]`）都匹配 → **所有标志被误判为 `positive_int`**；④ 否定模式 `''|*[!0-9]*)` 被误判为 `enum {''}` → `--jobs 4` 被误判非法。**修法**：`os.walk(docs)`；`(?:\bbash|\./)` + `a.strip('\'"')`；数值守卫锚定变量；token 循环识别否定模式。**变异 3/3 KILLED**。build/SP299-DOC-VALUES-THREE-DEFECTS.md。
- SP300：`check-doc-commands.py` 的 `\b` 前缀阻止 `./` 匹配——`re.finditer(r'\b(?:bash|\./)\s*(scripts/...)')` 的 `\b` 在 `./` 前（非单词字符）失败 → 7 个 `./scripts/` 调用（`docs/build/VERIFICATION_BUILD.md`）**从未被验证**。**修法**：正则改 `(?:\bbash|\./)`。真树 `4 → 8` 个脚本。**变异 1/1 KILLED**。build/SP300-DOC-COMMANDS-WORD-BOUNDARY.md。
- SP301：`check-doc-orphans.py` 漏扫 `examples/`——`all_text` 扫描 SRC/TESTS/DOCS/BENCH，**不扫 `examples/`** → 一个**仅在 `examples/` 使用**的宏会被误报为孤儿（与 SP291 同族）。当前无害（真树 0 个），但**结构性缺陷**。**修法**：新增 `EXAMPLES` + `examples_txt`，孤儿判定检查 `examples_txt`。真树仍 PASS。**变异 1/1 KILLED**。build/SP301-ORPHANS-EXAMPLES-SCAN.md。
- SP302：`check-doc-orphans.py` 的白名单改为单一事实源——`KNOWN` 硬编码 10 个宏名，与 `check-doc-macro-usage.py` 的 `WHITELIST`（带理由字典）**重复知识**（C4-C6）。**修法**：从 `check-doc-macro-usage.py` 导入 `WHITELIST`，`KNOWN = set(WHITELIST)`。真树仍 PASS。**变异 1/1 KILLED**。build/SP302-ORPHANS-SINGLE-SOURCE-WHITELIST.md。
- SP303：`documented_files()` 重复知识提取为共享模块——3 个脚本（args/commands/values）**逐字相同**（hash `cdf122e2`），新增扫描根需改 3 处，漏改即产生 SP298 同族盲区。**修法**：新增 `scripts/docgate_common.py`，三个门禁改为 `from docgate_common import documented_files`。**变异 1/1 KILLED**。build/SP303-DOCGATE-COMMON-EXTRACTION.md。
- SP304：`blocks()` 重复知识提取为共享模块——3 个脚本（enums/structs/typedefs）**逐字相同**（hash `940902f1`），新增围栏类型需改 3 处，漏改即产生扫描盲区（C4-C6）。**修法**：`docgate_common.py` 新增 `blocks()`，三个门禁改为导入。**变异 1/1 KILLED**。build/SP304-BLOCKS-COMMON-EXTRACTION.md。
- SP305：`code_blocks()` 统一到共享 `blocks()`——`check-doc-signatures.py` 的 `code_blocks()` 支持 `~~~` 围栏，`docgate_common.py` 的 `blocks()` 不支持（同一概念两种实现，C4-C6）。**修法**：`blocks()` 升级为支持 ```` ``` ````+`~~~`（generator），`check-doc-signatures.py` 改为导入。真树 0 个未闭合围栏。**变异 1/1 KILLED**。build/SP305-BLOCKS-UNIFY-FENCES.md。

  行为（纯提取器，无缺陷）；18 个脚本 `ROOT` 全为 `/mnt/f/AEAD`；
  `check-doc-api-comments.py`/`check-doc-field-comments.py` 的
  `DOCS = docs/api`（正确）；`check-doc-enum-comments.py` 只扫 `HDR`；
  `check-internal-comments.py`/`check-macro-shifts.py` 扫描范围正确。
  **本轮无缺陷**。build/SP306-SCAN-SCOPE-AUDIT-NO-DEFECT.md。
- SP307：`doc_snippets` CTest 注册与 snippet 引用排查——`docs/guide/` 引用
  8 个 snippet 全部存在（9 个）；`doc_snippets` 已注册 `--run` +
  `PASS_REGULAR_EXPRESSION "run=[1-9][0-9]*"`；glob 覆盖全部 9 个。
  **本轮无缺陷**。build/SP307-SNIPPET-REFERENCE-AUDIT-NO-DEFECT.md。
- SP308：功能性验证——C 代码构建 + 124/124 ctest 全过 +
  变异测试（`aead_ct_is_zero_u32` 改坏 → 编译门拦截，KILLED）。
  前序排查已穷尽门禁脚本的重复知识与扫描范围问题，转向功能性验证。
  **本轮无缺陷**。build/SP308-FUNCTIONAL-VERIFICATION.md。
- SP309：改进变异测试（ctest 层验证）——`aead_ct_is_zero_u32` 改坏
  （保留 `v` 使用，避免编译门拦截）→ ctest 层 **KILLED**（rc=8）；
  恢复后 124/124 全过。build/SP309-MUTATION-TEST-LAYER-VERIFICATION.md。
- SP310：等价变异测试——`>> 31` → `>> 30`（非等价）**存活** →
  测试**无法区分**该行为变化（`diff = 2^30` 边界未覆盖）。
  **测试盲区**（非代码缺陷）。build/SP310-EQUIVALENT-MUTATION-BLIND-SPOT.md。
- SP311：修正 SP310 的定性——`>> 30` 对 `diff ∈ 0..0xFF` 与 `>> 31`
  **完全等价**（0 个差异），非测试盲区。新增 `core_ct_memcmp_high_bits`
  测试（遍历 32 位）。build/SP311-EQUIVALENCE-CORRECTION.md。
- SP312：`stream_pad_ok` 的 `diff` 域分析——`diff |= (buf^pad) & in_pad`
  仍为字节异或或（`0..0xFF`），与 `aead_ct_memcmp` 同域。
  **修正 SP310 定性**（真等价变异，非盲区）。新增
  `modes_pkcs7_unpad_all_pads_and_positions` 测试。
  build/SP312-STREAM-PADOK-DOMAIN-ANALYSIS.md。
- SP313：真非等价变异验证——`& 1u` → `& 2u`（在 `v=0` 即相等缓冲区时
  非等价）→ ctest 层 **KILLED**（rc=8）。验证测试套件对非等价变异的
  敏感性。build/SP313-NON-EQUIVALENT-MUTATION-VERIFICATION.md。
- SP314：极性反转变异验证——`1u - f(v)` → `f(v)`（反转 `aead_ct_memcmp`
  返回值）→ ctest 层 **KILLED**（rc=8）。`core_ct_memcmp_polarity` 拦截。
  build/SP314-POLARITY-REVERSAL-MUTATION.md。
- SP315：`aead_tag_equal` 包装层极性反转验证——`return aead_ct_memcmp(...)`
  → `return 1 - aead_ct_memcmp(...)`（伪造接受）→ ctest 层 **KILLED**
  （rc=8）。build/SP315-TAG-EQUAL-POLARITY-MUTATION.md。
- SP316：TLS/AEAD tag 比较路径排查——`aead_tag_equal` 被 9 个 AEAD 模式
  共用（非 TLS 专用），极性契约由 SP315 验证（KILLED）。**无缺陷**。
  build/SP316-TAG-COMPARISON-PATHS-NO-DEFECT.md。
- SP317：性能基准验证——6/6 `bench_*` PASS；`check-floor-model.py`
  ALL PASS；`perf-floor-gate.sh` ghash ratio=1.0064 PASS。
  **无缺陷**。build/SP317-PERF-BENCHMARK-VERIFICATION.md。
- SP318：扩展 perf-floor-gate 验证——`sm4-ctr` ratio=1.0029 PASS、
  `aes-128-ctr` ratio=0.9097 PASS（2/2 performance，10/10 correctness，
  3/3 negative）。**无缺陷**。build/SP318-PERF-FLOOR-EXTENDED.md。
- SP319：剩余原语 perf-floor 验证——`poly1305` ratio=0.8379、
  `sha-512` 1.1382、`sha3-256` 0.9391、`sha3-512` 0.9133、
  `blake2b` 1.0313（5/5 PASS，含已知 gap）。**无缺陷**。
  build/SP319-PERF-FLOOR-REMAINING.md。
- SP320：跨架构 QEMU 矩阵验证——smoke 子集 **22/22 PASS**；完整矩阵在
  `test_aead_openssl_diff` 处 SLOW(expected)（QEMU 下已知慢，非缺陷）。
  **无缺陷**。build/SP320-QEMU-MATRIX-VERIFICATION.md。
- SP321：TLS 全版本验证——12/12 TLS 测试 PASS（TLS 1.0 `tls10_handshake`、
  TLS 1.2 `tls12_*`、TLS 1.3 `tls13_sm4`/`api_tls_handshake`、
  `tls_record`）。**无缺陷**。build/SP321-TLS-VERSION-COVERAGE.md。
- SP322：TLS 版本策略排查——记录层支持 SSL 3.0/TLS 1.0–1.3（非策略禁用）；
  `test_tls_handshake.c:472-491` 已验证版本门（未知版本拒绝、TLS 1.3
  不接受 MD5）。**无缺陷**。build/SP322-TLS-VERSION-POLICY-NO-DEFECT.md。
- SP323：TLS 1.0/1.1 套件禁用排查——`aead_tls_suite_status()` 提供套件
  状态分类（RFC 7465/8996/10015/9150 引用）；`test_tls_record.c:183-225`
  已验证。**无缺陷**。build/SP323-TLS-SUITE-STATUS-NO-DEFECT.md。
- SP324：套件状态分类 vs 阻止排查——`aead_tls_suite_status` 是纯报告
  函数（无调用者据此阻止）；套件选择由应用层负责，库提供记录层能力。
  **无缺陷**（设计如此）。build/SP324-SUITE-STATUS-VS-ENFORCEMENT.md。
- SP325：X.509 与 TLS 集成验证——`ctest -R x509` 4/4 PASS；
  `aead_x509_verify_chain`（`aead_x509.c:2223`）是 TLS 证书路径验证
  入口（含 `purpose_server` 检查）。**无缺陷**。
  build/SP325-X509-TLS-INTEGRATION.md。
- SP326：证书吊销与主机名匹配排查——CRL/OCSP **明确不在范围内**
  （`aead_x509.h:30-34`）；主机名匹配已实现（`aead_x509_check_host`，
  RFC 6125/9525）。**无缺陷**。build/SP326-REVOCATION-AND-HOSTNAME.md。
- SP327：`aead_x509_check_host` 测试覆盖排查——`test_x509.c:188-460`
  已覆盖 IPv4/IPv6/前导零/通配符/SAN 缺失/CN 回退；OpenSSL 差异测试。
  **无缺陷**。build/SP327-HOSTNAME-TEST-COVERAGE.md。
- SP328：异步示例与 async-usability 树验证——4 个示例在 async-usability
  （Debug+ASan）构建；`pq_slhdsa` Release 66 s vs Debug+ASan >120 s
  （构建配置差异，非缺陷）。**无代码缺陷**。
  build/SP328-ASYNC-EXAMPLES-AND-USABILITY-TREE.md。
- SP329：异步示例运行验证——`async_file_encrypt` seal/open 往返 OK
  （8192→8220→8192）；echo client/server 握手失败根因为端口 18443 被
  nginx 占用（环境冲突，非缺陷）。build/SP329-ASYNC-EXAMPLES-RUNTIME.md。
- SP330：KAT 覆盖门禁与 AEAD 测试覆盖审查——8 个 AEAD 模式测试覆盖
  完整（null/invalid/tamper/tag/boundary）；`check_kat_coverage.sh` rc=1
  为**误报**（camellia KAT 由 `test_camellia.c` 独立遍历），且该脚本为
  **孤儿门禁**（未接入门禁集）。**无代码缺陷**。
  build/SP330-KAT-COVERAGE-AND-AEAD-TESTS.md。
- SP331：修复 `check_kat_coverage.sh` 孤儿门禁——阶段 1 重写（区分
  verify_kats 目标与独立测试覆盖）；接入 `check-doc-gates.sh`（18 门禁）。
  变异测试 KILLED（rc=1→0）；ctest rc=0。**已修复**。
  build/SP331-FIX-ORPHANED-KAT-GATE.md。
- SP332：孤儿门禁扫描——25 个孤儿脚本中 **7 个独立门禁全部可执行且
  PASS**（text-encoding/missing/floor-model/digest-ship/tls1011/
  tls12-psk/isa-census）；但**未接入门禁集**（与 SP330 同型）。
  **无代码缺陷**。build/SP332-ORPHAN-GATE-SWEEP.md。
- SP333：独立门禁变异敏感性验证——`check-text-encoding.py`/
  `check-floor-model.py`/`digest-ship-check.sh` **3/3 KILLED**（rc=1→0）；
  `check-missing.sh`/`isa-census` 非门禁（审计/报告）。**无代码缺陷**。
  build/SP333-INDEPENDENT-GATE-MUTATION.md。
- SP334：修复 `vectors_index.md` 的 `/tmp` 路径违规——正文与代码块改为
  `$ROOT/.opencode/tmp/aead-docs/`（仓库内临时目录）；18 门禁 PASS。
  **已修复**。build/SP334-FIX-VECTOR-INDEX-TMP-PATH.md。
- SP335：KAT 向量一致性验证与 camellia 文档补全——13 个 header COUNT
  与文档记录**全部一致**（mismatches: 0）；`kat_camellia.h`（243 条）
  **未记录**→补表项 + 合计 422 + 修正 gen-kats 声明。**已修复**。
  build/SP335-KAT-CONSISTENCY-AND-CAMELLIA-DOC.md。
- SP336：修复 `gen-kats.py` 的 NameError——`:27` 使用 `ROOT` 但 `:28-29`
  才定义（脚本完全无法运行）；修复后 fail-closed（`FATAL: missing source
  document`）。变异 KILLED；18 门禁 PASS。**已修复**。
  build/SP336-FIX-GEN-KATS-NAMEERROR.md。









- SP340：修复 `build-all.sh` 的 `run_stage` rc 捕获缺陷——`if "$@"` 后
  `$?` 恒为 0（失败阶段报告 rc=0 且 exit 0）；改为 `"$@"` 后立即 `rc=$?`。
  A/B 验证 KILLED；18 处调用。**已修复**。
  build/SP340-FIX-RUN-STAGE-RC-CAPTURE.md。
- SP341：扫描 `if cmd; then ... fi; rc=$?` 同型缺陷——20 处 `rc=$?`
  全部紧跟命令（**无同型缺陷**）。**无缺陷**。
  build/SP341-SCAN-RC-CAPTURE-FAMILY.md。
- SP342：扫描管道后 `$?`/`PIPESTATUS` 缺陷——3 处管道后 `$?` 捕获
  **全部正确使用 `PIPESTATUS[0]`**（perf-floor-gate ×2、qemu-cross-suite）。
  **无缺陷**。build/SP342-SCAN-PIPESTATUS-FAMILY.md。
- SP343：命令替换 `$(... | ...)` 的 `PIPESTATUS` 语义审查——58 处赋值
  含管道，10 处测试值**全部正确**（`grep -c` 无匹配→`"0"`；`grep -oE`/
  `find`/`comm` 无匹配→空）。**无缺陷**。
  build/SP343-COMMAND-SUBSTITUTION-PIPESTATUS.md。
















  build/SP348-PKCS7-UNPAD-BOUNDARIES.md。
- SP349：`aead_tag_equal` 调用方极性审查——9 处调用全部 `!= 0` 拒绝
  （契约 0=相等）；参数对称无关。**无缺陷**。
  build/SP349-TAG-EQUAL-POLARITY-AUDIT.md。
- SP350：`aead_secure_zero` 实现与测试覆盖审查——`volatile` + 128/64 位
  批量 + 字节收尾；测试覆盖全长度/对齐 + canary；`soft_core` PASS。
  **无缺陷**。build/SP350-SECURE-ZERO-REVIEW.md。
- SP351：反汇编验证 `aead_secure_zero` 的 volatile 写——`-O3` 下
  **16 处 `movb` + 3 处 `movaps`**（pxor 零），写全部保留（未消除）。
  **无缺陷**。build/SP351-SECURE-ZERO-DISASM.md。
- SP352：`aead_ct_memcmp` 的 NULL 处理与长度边界审查——`len==0` 先于
  NULL 检查（不解引用）；`len` 公开 → 分支顺序无泄露；`soft_core` PASS。
  **无缺陷**。build/SP352-CT-MEMCMP-NULL-AND-LEN.md。
- SP353：`aead_memxor` 的 NULL 处理与重叠契约审查——NULL 先于循环；
  契约明确不重叠（调用方责任）；`soft_core` PASS。**无缺陷**。
  build/SP353-MEMXOR-NULL-AND-OVERLAP.md。
- SP354：`aead_memxor` 调用点契约扫描——`src/` 无调用（公开 API）；
  契约「不得重叠」已文档化（`docs/api/aead_common.en.md:364`）。
  **无缺陷**。build/SP354-MEMXOR-CALL-SITE-SCAN.md。
- SP355：`aead_common.h` 公开 helper 调用点与契约扫描——20 个 `AEAD_API`
  helper **全部有调用点**（最少 `aead_ctx_align` 4 处）；未知 kind→0。
  **无缺陷**。build/SP355-COMMON-HELPERS-CALL-SITE-SCAN.md。
- SP356（已纠正）：`aead_ctx_kind_of`/`aead_ctx_state` 非法输入与测试覆盖
  审查——`aead_hdr_sane` 四重检查（magic+ABI+kind+state），非法→FREE；
  `aead_ctx_state` **无调用方**（死代码）；`aead_ctx_kind_of` 有调用方但
  `test_modes.c:1610`）与调用方（`aead.hpp` 7 处 + `aead_key_sane`）。
  **无缺陷**。build/SP356-CTX-KIND-OF-STATE-REVIEW.md。
- SP357：`aead_hdr_sane` magic/kind 绑定验证 + SP356 结论纠正——
  magic=BASE^kind（自洽校验用头中 kind，类型校验用调用方 kind）；
  **纠正 SP356 错误**（`aead_ctx_state` 实为 6 处测试，非死代码）。
  **无缺陷**。build/SP357-HDR-SANE-AND-SP356-CORRECTION.md。
- SP358：`aead_hdr_valid` 调用点审计——**53/53 全部检查返回值**（扫描器
  4 处误报已人工确认）；kind 与变量类型 53/53 匹配。**无缺陷**。
  build/SP358-HDR-VALID-CALL-SITES.md。
- SP359：`aead_key_sane` 与 key 访问器非法输入处理审查——三重检查；
  访问器非法→NONE/AUTO/0；`aead_key_clear` NULL 安全；`soft_core` PASS。
  **无缺陷**。build/SP359-KEY-SANE-AND-ACCESSORS.md。
- SP360：`aead_status_str` switch 覆盖完整性审查——**20/20 完整覆盖**
  （无遗漏/多余/重复 + default）；测试覆盖全枚举 + 未知值 + 不含数字。
  **无缺陷**。build/SP360-STATUS-STR-SWITCH-COVERAGE.md。






















































































































































  `a==b` 一处差异（ranges 计重叠/partial 计合法原地）；320 组合穷举
  仅此差异；调用方用法一致。**无缺陷**。
  build/SP398-RANGES-VS-PARTIAL-OVERLAP.md。
- SP399：`block_key_get` 的 `want_sm4` 校验——NULL/hdr_valid/
  cipher↔want_sm4 一致/AES rounds∈{10,12,14}/poison 拒绝；
  9/9 向量正确。**无缺陷**。build/SP399-BLOCK-KEY-GET-VALIDATION.md。
- SP400：`aead_cipher_block_size` switch 覆盖——AES/SM4→16、
  CHACHA20→32、default（含 NONE）→0；枚举 6 值与契约一致。
  **无缺陷**。build/SP400-CIPHER-BLOCK-SIZE-SWITCH.md。
- SP401：`aead_backend_is_poison` 调用方覆盖——`0xFF` 哨兵比较；
  12 处调用覆盖 block/chacha20/poly1305/xts/ccp/mac 路径。
  **无缺陷**。build/SP401-BACKEND-IS-POISON-CALLSITES.md。
- SP402：`aead_cipher_name`/`aead_mode_name` 未知值路径——
  cipher 6 cases 全覆盖、mode 16 cases 全覆盖；default→"unknown"
  （never NULL）。**无缺陷**。build/SP402-CIPHER-MODE-NAME-UNKNOWN-PATH.md。
- SP403：`aead_backend_name` 枚举覆盖——13 cases 全覆盖
  （`AUTO=0..LOONGARCH=12`）；default→"unknown"（never NULL）。
  **无缺陷**。build/SP403-BACKEND-NAME-SWITCH.md。
- SP404：`aead_poison_check` 调用方覆盖——`src/` 0 处、`tests/` 0 处；
  `AEAD_INLINE` internal，**死代码**（同族 SP345）。
  build/SP404-POISON-CHECK-CALLSITES.md。
- SP405：`aead_key_sane` 调用方覆盖——3 处公开访问器（cipher/
  backend/rounds），失败返回 NONE/AUTO/0 安全默认。**无缺陷**。
  build/SP405-KEY-SANE-CALLSITES.md。
- SP406：`aead_key_clear` 调用方覆盖与清零完整性——
  `secure_zero(sizeof(*key_ctx))` 清零 384 字节全结构体；生产 7 处；
  公开 API。**无缺陷**。build/SP406-KEY-CLEAR-COVERAGE.md。
- SP407：`aead_cipher_key_len_ok` switch 覆盖——AES {16,24,32}、
  SM4/CHACHA20 各自常量、default→0；5 个有效 cipher 全覆盖。
  **无缺陷**。build/SP407-CIPHER-KEY-LEN-OK-SWITCH.md。
- SP408：`aead_key_init_ex` 与 `aead_key_init` 差异及 backend 校验——
  `_ex` 先清零再校验 NULL/cipher 域/key_len/backend_resolve；
  `init` 委托 `_ex(AUTO)`。**无缺陷**。
  build/SP408-KEY-INIT-EX-BACKEND-CHECK.md。
- SP408：`aead_key_init_ex` 与 `aead_key_init` 差异及 backend 校验——
  `_ex` 先清零再校验 NULL/cipher 域/key_len/backend_resolve；
  build/SP409-SECURE-ZERO-CALLERS.md。
- SP410：`aead_key_fail` 错误路径清零——`key_ctx` 全清零（含
  schedule）；`h` 为派生常量非原始密钥；失败路径不可达（poison
  提前拦截）。**无缺陷**。build/SP410-KEY-FAIL-PATH.md。
- SP411：`aead_key_dbl` 调用方覆盖与重复实现——2 处调用；与
  `aead_dbl_128` 语义等价（8/8 向量）但**重复实现**（违反 C7-C9，
  `aead_api_internal.h:60-67` 明确禁止复制）。**缺陷**。
  build/SP411-KEY-DBL-CALLERS.md。
- SP412：`aead_key_encrypt_block` soft 回退 `note_use` 计数语义——
  2 处 `note_use(SOFT)`（index 1）；表钳制 + 原子递增；符合 SCOPE
  契约。**无缺陷**。build/SP412-KEY-ENCRYPT-SOFT-NOTE-USE.md。
- SP413：`aead_backend_resolve` env 交互完整性——优先级链
  poison→env→requested→forced→best→soft；14/14 向量正确。
  **无缺陷**。build/SP413-BACKEND-RESOLVE-ENV.md。
- SP414：`aead_backend_available`/`compiled`/`has_table` 门控——
  AUTO→0、SOFT→1、其他→cpu_supports；compiled 委托 has_table；
  `TABLE_LEN==COUNT`。**无缺陷**。build/SP414-BACKEND-GATE-CHECKS.md。
- SP415：`aead_backend_best`/`pick_best` 选型顺序——12 项全覆盖
  无遗漏/重复、SOFT 末位；CAS 单次写入 `g_cpu_best`。**无缺陷**。
  build/SP415-BACKEND-BEST-PICK-ORDER.md。
- SP416：`aead_cpu_supports` 位映射——12/12 非 AUTO 后端全覆盖；
  x86 依赖链单调（GFNI→AVX512→VAES→AVX2→AESNI）；MIPS64 由
  `has_table` 判定。**无缺陷**。build/SP416-CPU-SUPPORTS-BITMAP.md。
- SP417：`aead_cpu_detect` 架构分派——8 分支 + `#else` 兜底；
  8 定义 9 调用（arm 复用）、0 缺失。**无缺陷**。
  build/SP417-CPU-DETECT-ARCH-DISPATCH.md。
- SP418：`aead_backend_note_use` 调用点覆盖——75 处真实调用
  跨 11 文件；SOFT:40/NEON:8/宏:9；6 类原语全覆盖。**无缺陷**。
  build/SP418-NOTE-USE-CALLERS.md。
- SP419：`aead_cpu_features`/`use_counts`/`env_status`/`forced`
  访问器契约——先 init 后原子加载；`use_counts` 纯表读取；
  `FORCE_BAD`→AUTO。**无缺陷**。build/SP419-CPU-ACCESSOR-CONTRACTS.md。
- SP420：`aead_backend_announce` 副作用与 `cpu_init` CAS 并发——
  announce 仅 REPORT（发布构建 no-op）；CAS 单次初始化 + 有界
  yield 等待。**无缺陷**。build/SP420-ANNOUNCE-AND-INIT-CAS.md。
- SP421：`aead_cpu_has` mask 语义——`mask==0`→1；否则全包含；
  20+ 处调用（位或组合）。**无缺陷**。build/SP421-CPU-HAS-MASK.md。
- SP422：`aead_backend_selftest`/`selftest_all` KAT 覆盖与守卫——
  selftest 架构守卫 + default；selftest_all 遍历 12 后端全覆盖。
  **无缺陷**。build/SP422-BACKEND-SELFTEST-COVERAGE.md。
- SP423：`aead_init` CAS 状态机——UNINIT/BUSY/OK/FAIL；CAS 单次
  初始化 + 等待循环；`NOT_SUPPORTED` 回退 SOFT。**无缺陷**。
  build/SP423-INIT-CAS-STATE-MACHINE.md。
- SP424：`aead_parse_backend` 名称解析——26 项名称表（13 规范名
  + 13 别名）；13/13 后端全覆盖；`unknown` 非后端名。**无缺陷**。
  build/SP424-PARSE-BACKEND-NAMES.md。
- SP425：`aead_name_eq` 实现——大小写不敏感逐字符 + 长度相等；
  14/14 向量正确；前缀安全。**无缺陷**。
  build/SP425-NAME-EQ-SEMANTICS.md。
- SP426：`aead_ops_for` 分派——越界/NULL→soft_ops；指针数组
  14 槽（AUTO+13 后端）；38 处调用；never NULL 契约符合。
  **无缺陷**。build/SP426-OPS-FOR-DISPATCH.md。
- SP427：`AEAD_*_TABLE` 宏条件编译——SP4 各架构 `#if`/`#else NULL`；
  NEON 3 分支（counted/uncounted/NULL）。**无缺陷**。
  build/SP427-ARCH-TABLE-MACROS.md。
- SP428：`aead_soft_ops` 槽位覆盖——22 字段 vs 22 槽完全对齐；
  11 非 NULL + 11 NULL（soft 不提供）；修正 SP394 的 24 误记。
  **无缺陷**。build/SP428-SOFT-OPS-SLOT-COVERAGE.md。
- SP429：`aead_neon_counted_ops` 与 `aead_neon_ops` 槽位对应——
  22 vs 22，0 NULL 模式不匹配（剥离注释后）。**无缺陷**。
  build/SP429-NEON-TABLES-SLOT-MATCH.md。
- SP430：`aead_soft_selftest` KAT 覆盖——AES-128（FIPS-197）+
  SHA-256（abc）；双向验证 + 全路径清零；Python 计算验证通过。
  **无缺陷**。build/SP430-SOFT-SELFTEST-KAT.md。
- SP431：`aead_x86_selftest` KAT 覆盖——AES 三档+CTR+GHASH+SM4；
  三重守卫 + 全路径清零；Python 独立验证（FIPS-197/GB/T 32907）。
  **无缺陷**。build/SP431-X86-SELFTEST-KAT.md。
- SP432：`aead_arm_selftest` KAT 覆盖——AES 三档+CTR/CBC+SM4+GHASH；
  绝对 KAT + soft 一致性 + 全路径清零；Python 独立验证
  （FIPS-197/GB/T 32907/NIST GCM）。**无缺陷**。
  build/SP432-ARM-SELFTEST-KAT.md。
- SP433：`aead_sp4_selftest` KAT 覆盖——5 架构 + AES/CTR/CBC/
  ChaCha/GHASH/Poly1305/GCM；绝对 KAT + soft 一致性；
  Python 独立验证（FIPS-197/RFC 8439/NIST GCM）。**无缺陷**。
  build/SP433-SP4-SELFTEST-KAT.md。
- SP434：SP432/433 遗留补验——`sp4_p1305_msg`（34B RFC 8439）+
  CBC 双向 soft 一致性 + IV 一致性 + gcm_fused 组合验证。
  **无缺陷**。build/SP434-SP432-433-FOLLOWUPS.md。
- SP435：`aead_cpu_pick_best` 选择逻辑——12 项优先级链 + 双重守卫；
  与枚举 14 项对齐（0 缺失 0 多余）；CAS + 无锁等待。**无缺陷**。
  build/SP435-CPU-PICK-BEST.md。
- SP436：`aead_backend_resolve` env 交互——NULL/init/poison/env/
  forced/best 全路径 + announce；parse 表 26 行覆盖 13 后端；
  别名全部一致。**无缺陷**。build/SP436-BACKEND-RESOLVE-ENV.md。
- SP437：`aead_backend_compiled` ≡ `has_table`；`aead_ops_for` 越界→SOFT；
  `g_backend_tables` 13 槽两架构分支均对齐；POISON 0xFF 越界安全。
  **无缺陷**。build/SP437-BACKEND-TABLE-EQUIV.md。
- SP438：`aead_key_*` 域剩余——init_ex 全路径清零（5 处）+
  `aead_key_dbl` GF(2^128) 语义正确（5/5 向量）+ sane/clear/fail。
  **无缺陷**。build/SP438-KEY-DOMAIN-REMAINING.md。
- SP439：`aead_cipher_*` 域——3 函数 5 cipher 全覆盖（0 缺失）；
  常量 16/64/16/32 一致；AES key_len_ok 接受三种长度。**无缺陷**。
  build/SP439-CIPHER-DOMAIN.md。
- SP440：`aead_mode_*` 域——16 cases 全覆盖 mode 枚举（0 缺失）；
  default "unknown"。**无缺陷**。build/SP440-MODE-DOMAIN.md。
- SP441：`aead_hdr_*`/`aead_ctx_*` 域——sane 四重校验 + init 8 字段
  一致；kind 19 项/state 5 项枚举对齐。**无缺陷**。
  build/SP441-HDR-CTX-DOMAIN.md。
- SP442：`aead_status_str` 域——20 cases 全覆盖 status 枚举（0 缺失）；
  default "unknown status"。**无缺陷**。build/SP442-STATUS-DOMAIN.md。
- SP443：`aead_atomic_*` 域——load/store/cas 三原语 GNU/MSVC/plain
  三路径语义正确；5 文件调用（23/18/7）。**无缺陷**。
  build/SP443-ATOMIC-DOMAIN.md。
- SP444：`aead_backend_note_use` 计数——越界→AUTO 槽；
  GNU RELAXED/MSVC Increment64/plain；hooks 符号无条件 + 行为 opt-in。
  **无缺陷**。build/SP444-BACKEND-NOTE-USE.md。
- SP445：`aead_cpu_detect` 平台分支——9 分支 + default；
  8 宏 8 函数全在；`AEAD_CPU_ARCH_ARM` 分支不可达（死代码，非功能缺陷）。
  build/SP445-CPU-DETECT-PLATFORM.md。
- SP446：`aead_init` CAS 状态机（4 态）+ `aead_selftest_all` 12 后端
  遍历；集合与 pick_best 对齐（0 缺失 0 多余）。**无缺陷**。
  build/SP446-INIT-SELFTEST-ALL.md。
- SP447：`aead_ct_*` 域——memcmp 常量时间 + is_zero 无分支 +
  eq_u8 包装；12 文件调用。**无缺陷**（SP345 死代码结论已推翻）。
  build/SP447-CT-DOMAIN.md。
- SP448：`aead_memxor`/`partial_overlap`/`tag_equal`/`pkcs7_unpad`
  语义——7/7 边界向量 + stream_pad_ok 无分支 + 短缓冲处理。**无缺陷**。
  build/SP448-MEMXOR-OVERLAP-TAG-PKCS7.md。
- SP449：`aead_secure_zero` 三路径（volatile 128/64/字节）正确；
  `aead_ranges_overlap` 与 `partial_overlap` 语义矛盾（a==b 时前者返
  1，后者返 0）且无调用方（死代码）；`wipe128_t`/`block_api` 不存在。
  **无缺陷（secure_zero）；发现 1 处语义矛盾+死代码**。
  build/SP449-SECURE-ZERO-OVERLAP.md。
- SP450：soft AES-128/192/256（FIPS-197）实现——expand_key/encrypt/
  decrypt 8 原语全部存在；C 编译独立验证：AES-128 KAT OK、encrypt->decrypt
  往返 OK、轮数 10/12/14 正确。**无缺陷**。build/SP450-SOFT-AES-FIPS197.md。
- SP451：soft SM4（GB/T 32907-2016）实现——expand_key/encrypt/decrypt
  核心原语全部存在；C 编译独立验证：GB/T 32907 KAT OK、encrypt->decrypt
  往返 OK。**无缺陷**。build/SP451-SOFT-SM4-GBT32907.md。
- SP452：soft ChaCha20（RFC 8439）实现——block_ietf/xor/permute/
  quarter_round 核心原语全部存在；C 编译独立验证：RFC 8439 §2.3.2
  keystream KAT OK。**无缺陷**。build/SP452-SOFT-CHACHA20-RFC8439.md。
- SP453：soft Poly1305（RFC 8439 §2.5.2）实现——p1305_init/block/
  poly1305_soft 核心原语全部存在；C 编译独立验证：RFC 8439 §2.5.2
  标签 KAT OK。**无缺陷**。build/SP453-SOFT-POLY1305-RFC8439.md。
- SP454：soft SHA-256（FIPS 180-4）实现——sha256_block/compress/
  compress_bulk 核心原语全部存在；C 编译独立验证：SHA-256("abc") KAT OK。**无缺陷**。
  build/SP454-SOFT-SHA256-FIPS180-4.md。
- SP455：HMAC-SHA256/HKDF-SHA256 封装层审查——全库零命中，
  src/soft/ 仅有 sha256_soft.c 原语，未实现 HMAC/HKDF。**非缺陷**。
  build/SP455-HMAC-HKDF-ABSENT.md。
- SP456：soft SHA-1 / SHA-512（FIPS 180-4）实现——block/compress/
  compress_bulk 核心原语全部存在；C 编译独立验证：SHA-1("abc") + SHA-512("abc") KAT OK。**无缺陷**。build/SP456-SOFT-SHA1-SHA512-FIPS180-4.md。
- SP457：soft SHA-3 / Keccak-f[1600]（FIPS 202）实现——
  aead_keccak_f1600 24 轮 theta/rho/pi/chi/iota 全对齐；
  C 编译独立验证：SHA3-256("abc") KAT OK。**无缺陷**。
  build/SP457-SOFT-SHA3-FIPS202.md。


## SP237（2026-11-08）：五项代码清理（用户决策 1-c/2-a/3-a/4-b/5-b）
| 项 | 决策 | 符号 | 处置 | 证据 |
|---|---|---|---|---|
| D-492 | (c) 接受偶发并标注为已知噪声 | `tests/modes/test_constant_time.c` | discover.md D-492 改"已闭环"；不改阈值、不加重试 | `.opencode/discover.md:1506` |
| SP345 | (a) 删除 | `aead_ct_eq_u8`（`src/core/aead_internal.h:348`） | 零调用方，已移除 | `grep aead_ct_eq_u8 src/` 0 命中 |
| SP404 | (a) 删除 | `aead_poison_check`（`src/core/aead_api_internal.h:74`） | 零调用方，已移除 | `grep aead_poison_check src/` 0 命中 |
| SP411 | (b) 统一 | `aead_key_dbl` → `aead_dbl_128` | `src/core/aead_key.c:170-171` 改用公共实现，静态副本已移除 | `grep aead_key_dbl src/` 0 命中 |
| SP449 | (b) 统一语义 | `aead_ranges_overlap` | a==b → 0，与 `aead_partial_overlap`（`src/aead/aead_common.c:36`）一致；`tests/soft/test_core_utils.c:290` 已改 | `src/core/aead_core.c:204-206` |
| D-492 | (c) 接受偶发并标注为已知噪声 | `tests/modes/test_constant_time.c` | discover.md D-492 改"已闭环"；不改阈值、不加重试 | `.opencode/discover.md:1506` |
| SP345 | (a) 删除 | `aead_ct_eq_u8`（`src/core/aead_internal.h:348`） | 零调用方，已移除 | `grep aead_ct_eq_u8 src/` 0 命中 |
| SP404 | (a) 删除 | `aead_poison_check`（`src/core/aead_api_internal.h:74`） | 零调用方，已移除 | `grep aead_poison_check src/` 0 命中 |
| SP411 | (b) 统一 | `aead_key_dbl` → `aead_dbl_128` | `src/core/aead_key.c:170-171` 改用公共实现，静态副本已移除 | `grep aead_key_dbl src/` 0 命中 |
| SP449 | (b) 统一语义 | `aead_ranges_overlap` | a==b → 0，与 `aead_partial_overlap`（`src/aead/aead_common.c:36`）一致；`tests/soft/test_core_utils.c:290` 已改 | `src/core/aead_core.c:204-206` |

C0：build-deliver 0 error 0 warning；ctest 124/124；变异测试 4/4 红→绿（dbl-mask、dbl-shift、dbl-decl、overlap-eq）。

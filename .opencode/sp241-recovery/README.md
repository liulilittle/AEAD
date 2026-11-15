# SP241 恢复资产（重建版）

> **醒目声明：本目录为重建版，非原始逐字；产品签名需按恢复后实际头文件核对。**
> `test_arm_sve2_sha256.c` 与 `apply_sp241.py` 是 2026-11-12 依据规格重建的，不是 2026-11-13 原文（原文随 `.opencode` 重置丢失）。其中 `run_sp241_checks.sh` 为主代理上一轮亲写原文的逐字落盘（verbatim），其余三文件为忠实结构重建，编译前必须核对签名。

## 1. 恢复背景（两次事故）

- **第一次事故**：2026-11-11 12:57，`F:\AEAD` 源树被外部清空。13:36–16:16 曾把 SP241 成果保全到 `F:\AEAD\.opencode\sp241-recovery\`。
- **第二次事故**：2026-11-11 21:47–22:09，`.opencode\` 被重置为 opencode 插件 node 项目（`package.json` 依赖 `@opencode-ai/plugin 1.19.5`），四个记忆文件（memory.md / plan.md / process.md / discover.md）与整个 `sp241-recovery\` 全部丢失。
- **当前状态（2026-11-15 更新）**：源树**已恢复**，`src/`、`tests/`、`include/`、`CMakeLists.txt` 均在位。`run_sp241_checks.sh` 已实跑至 `ALL SP241 CHECKS GREEN`（4 入口 ctest 全绿、objdump 320 SVE 助记符、变异 RED→GREEN、native 70/70、perf-floor-gate `SUMMARY: PASS`），见 `docs/reports/SP241-SVE2-SHA256-KAT.md`。下文第 1/6–8 节的「恢复后执行顺序」为历史操作说明，**不代表未验证**。
- 历史（2026-11-11）：顶层曾仅 `.opencode\`、`build\`（空）、`scripts\`（空）；`src\`、`tests\`、`include\`、`CMakeLists.txt` 全缺，当时无法编译、无法跑 ctest。

## 2. 四文件清单

| 文件 | 性质 | 作用 |
| --- | --- | --- |
| `run_sp241_checks.sh` | 主代理原文 verbatim（逐字） | 源树恢复后的 6 步验证清单（幂等落地→交叉编译→4 ctest→objdump SVE 指令→变异红绿→原生 C0/指纹门） |
| `apply_sp241.py` | 重建版 | 幂等落地三处编辑：拷贝测试、插头文件声明、插 4 条 CMake ctest 入口 |
| `test_arm_sve2_sha256.c` | 重建版 | 4 个 AEAD_TEST 直接 KAT（绝对 KAT / 对齐 soft / 门控对 auxv / 隐藏 SVE2 回退） |
| `README.md` | 重建版 | 本说明 |

## 3. 源树恢复后的执行顺序

在 WSL（Ubuntu 24.04，python3 3.12.3）侧执行：

```bash
cd /mnt/f/AEAD
python3 .opencode/sp241-recovery/apply_sp241.py /mnt/f/AEAD
bash .opencode/sp241-recovery/run_sp241_checks.sh /mnt/f/AEAD
```

`apply_sp241.py` 幂等：第二次运行三动作全部 `SKIP`，文件字节不变。`run_sp241_checks.sh` 前置条件：恢复出来的树必须**含 SVE2 内核** `src/arm/sve2_kernels.c` 且其中有 `aead_arm_sve2_sha256_blocks`（否则第 1 步即 `STOP`，说明恢复的是 pre-SVE2 旧树）。

## 4. 头文件声明片段（动作 B）

`apply_sp241.py` 在 `src/arm/aead_arm_internal.h` 的锚点

```c
int aead_arm_sve2_available(void);
```

之后插入（若尚不存在 `aead_arm_sve2_sha256_blocks`）：

```c
void aead_arm_sve2_sha256_blocks(uint8_t state[32], const uint8_t *data, size_t nblocks);
```

> 该签名与 `uint8_t state[32]` / `size_t nblocks` 的实际形态，须按恢复后 `src/arm/aead_arm_internal.h` 核对；`test_arm_sve2_sha256.c` 文件头已标明同样的待核对要求（还包括 `src/core/aead_digest_internal.h` 里的 `aead_sha256_compress_bulk` / `aead_store_be64` 与测试 harness 的 `AEAD_TEST` / `AEAD_TEST_MAIN`）。

## 5. CMake snippet（动作 C）

在 `tests/arm/CMakeLists.txt` 中 `arm_sve2_chacha20_no_sve_cpu` 所在块、位于 `    endif()` 之前，插入 1 个默认入口 + 3 个 `add_test(NAME ...)` 入口，写法参照既有 `arm_sve2_chacha20_*` 入口：

```cmake
    aead_add_test(arm_sve2_sha256
        SOURCES test_arm_sve2_sha256.c
        LINK_LIBS aead)

    add_test(NAME arm_sve2_sha256_force_sve
        COMMAND test_arm_sve2_sha256)
    set_tests_properties(arm_sve2_sha256_force_sve PROPERTIES
        ENVIRONMENT "QEMU_CPU=max;AEAD_SVE2_TEST_REQUIRE=1")

    add_test(NAME arm_sve2_sha256_no_sve_cpu
        COMMAND test_arm_sve2_sha256)
    set_tests_properties(arm_sve2_sha256_no_sve_cpu PROPERTIES
        ENVIRONMENT "QEMU_CPU=cortex-a53")

    add_test(NAME arm_sve2_sha256_gate_closed
        COMMAND test_arm_sve2_sha256)
    set_tests_properties(arm_sve2_sha256_gate_closed PROPERTIES
        ENVIRONMENT "AEAD_ARM_DISABLE_SVE2=1")
```

环境变量要点：`QEMU_CPU=max` 入口必须配 `AEAD_SVE2_TEST_REQUIRE=1` + `require_or_fail()`，否则无 SVE2 的 qemu 会因 skip 而**假绿**（见 memory.md E 类原则）；`QEMU_CPU=cortex-a53` 无 SVE2；`AEAD_ARM_DISABLE_SVE2=1` 强制关 gate。4 个 ctest 入口即：`arm_sve2_sha256`（默认）、`arm_sve2_sha256_force_sve`、`arm_sve2_sha256_no_sve_cpu`、`arm_sve2_sha256_gate_closed`。

## 6. 验证清单（源树恢复后，按 run_sp241_checks.sh 顺序）

1. `apply_sp241.py` 幂等落地三处（二次运行全 SKIP）。
2. aarch64 交叉树干净编译（`0 error 0 warning`）。
3. **4 个 ctest 入口**全绿（`ctest -R '^arm_sve2_sha256'`），并捕获 `raw HWCAP2=0x...` 行。
4. **objdump SVE 指令证据**：`aarch64-linux-gnu-objdump -d sve2_kernels.c.o` 数出 SVE-only 架构助记符 `N>0`（`xar|revb|ld1w|st1w|ptrue|movprfx|whilelo|sel...`，**不含标量通用 `add/eor/lsr`**；ACLE intrinsic 名带 `sv` 前缀，真实助记符无 `sv`）。绿 KAT 本身不能证明 ISA 路径被编进二进制（可能全跑在 soft 回退上而假绿，见 memory.md）。
5. **变异红→绿**：把 SVE 消息调度 `SIG0` 的 `rotr 11` 改成 `6` → `arm_sve2_sha256_force_sve` 必须 RED（证明测试真在跑被改路径）→ 还原 → 全 GREEN。
6. **原生 build-deliver C0**：`cmake --build build-deliver` 零错零警告 + 全量 `ctest` 绿；任一 `src/` 编辑后 **perf-floor-gate 指纹重生成**（`scripts/perf-floor-gate.sh --build-dir build-deliver --allow-known-gap`）须 `SUMMARY: PASS`（sha-512 为文档化 known-gap）。
7. **W8 四文件同步**（memory.md / plan.md / process.md / discover.md）。
8. 产出报告 `build/SP241-SVE2-SHA256-KAT.md`。

## 7. SVE2 可达性证据

- `qemu-aarch64 -cpu max` 与 `-cpu cortex-a710` → `HWCAP_SVE=1`、`HWCAP2_SVE2=1`。
- `qemu-aarch64 -cpu cortex-a53` 与 `-cpu neoverse-n1` → SVE/SVE2 均为 `0`。
- 工具链可用：`aarch64-linux-gnu-gcc`、`aarch64-linux-gnu-objdump`；`qemu-aarch64 -L /usr/aarch64-linux-gnu`。
- 交叉配置：`-DCMAKE_TOOLCHAIN_FILE=scripts/toolchains/aarch64-linux-gnu.cmake`、`CMAKE_CROSSCOMPILING_EMULATOR="qemu-aarch64;-L;/usr/aarch64-linux-gnu"`。

## 8. 边界与未验证项

- 本目录只放重建资产；**不修改** `.opencode\` 下四个记忆文件（那是主代理职责）。
- 桩树自测只覆盖 `apply_sp241.py` 的幂等/插入位置逻辑，放在 `F:\AEAD\.opencode\tmp\` 下，不污染 `F:\AEAD` 根。
- **SP241 已验证（2026-11-15 实跑）**：4 入口 ctest 全绿、objdump 320 SVE 助记符、变异 RED→GREEN、native ctest 70/70、perf-floor-gate `SUMMARY: PASS`；报告 `docs/reports/SP241-SVE2-SHA256-KAT.md`。
- 诚实边界：qemu 模拟非真硅片；真硅片 R12/TVLA-perf 类项目仍为环境限制，本目录的验证不含这些。

## 9. 校验器适用版本（2026-11-15 轮 459 声明）

- `.opencode/tmp/sp287/sp287_check.py`（37 条不变量）与 `.opencode/tmp/sp292/sp292_manifest.py`
  描述的是 **2026-11-13 的长链**（含 `sp241_preflight` / `SP241_CANON4` / `flock` / per-run
  `LOGDIR` / STEP5 三守卫等 32 项加固）。该长链在 2026-11-14 轮 351 树恢复时被**适配现树的短链**
  替换（toolchain 路径 `scripts/toolchains/`→`cmake/`、`apply_sp241.py` 换两阶段版、`test.c`
  换 harness、CMake 锚点变更），长链仅存于 `.opencode/backups/run_sp241_checks.sh.2026111*.post-sp31*`。
- 因此这两个校验器对**现树**结构性 RED（sp287 `DRIFT_COUNT=32`、sp292 的 orphan/duplicate），
  **属校验器版本与资产版本不匹配，不是产品缺陷**。禁止为让它们变绿而回灌长链（长链与现树不兼容，
  已实跑确认 preflight 5 项 STOP）。
- `.opencode/tmp/sp302/mem_hash_anchor.py`、`.opencode/tmp/sp323/evidence_ref_check.py`、
  `.opencode/tmp/sp328/verifier_liveness.py` 与版本无关，对现树 GREEN。
- 待办（需用户决策）：是否为短链重建一套等价校验器，或长期保留双版本并显式标注适用范围。

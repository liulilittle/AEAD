# SP236 — 树覆盖门禁接入 build-all；修 qemu 矩阵的 TIMEOUT 与 SIGILL 三处缺陷

## 一、把 `check-tree-coverage.sh` 接进 `build-all.sh`

`build-all.sh` 新增 **阶段 13「tree coverage gate」**，默认开启，`--quick` 也跑
（一棵树悄悄不再被执行，正是其他阶段都看不见的那类回归），可用
`--no-tree-coverage` 跳过。`--help` 的 Usage 与阶段列表已同步更新。

**接线即见效**：首次完整跑 `build-all.sh --quick --no-msvc` 时，前 12 阶段全绿，
但工具超时（1800 s）中断在 qemu matrix；`check-tree-coverage.sh` 立刻报
**1 GAP**（`build-deliver` 与 `wsl-release-native` 的 LastTest 被覆盖/清空）并 exit 1
——证明该门禁能捕获"流水线自己弄丢的执行记录"（D-479 的后果）。

## 二、`aead_openssl_diff` 在 qemu 下必然超时（D-488）

现象：矩阵报 `TIMEOUT`（2 处），但**测试本身是 PASS**（rc=0）。
取证：该测试做 3600 次 OpenSSL 比对，ctest 自身预算 900 s；本机原生 **33.4 s**，
qemu-user 在 bignum 密集的 OpenSSL 路径上慢 **5.7x** ⇒ **190–202 s**，
超过矩阵的 120 s 统一预算。逐 CPU 实测（soft，rc 全为 0）：

| CPU | 耗时 |
|---|---|
| qemu64 / Nehalem | 190 s |
| Westmere | 193 s |
| Haswell | 195 s |
| Skylake-Client | 202 s |
| Skylake-Server | 197 s |
| max | 190 s |

修法：按既有 `SLOW` 规则（`test_pq_slhdsa` 同款语义）在 `tests/qemu-matrix.expect`
加 `test_aead_openssl_diff ... SLOW`，只豁免超时，崩溃/FAILED 仍算失败。
ARM 模型不列：该测试 `find_package(OpenSSL)` 在 `CMAKE_CROSSCOMPILING` 下不注册。

**变异测试**：删掉该规则 → `--only test_aead_openssl_diff` 7 个 cell 全 `TIMEOUT`、
`failed: 7`、`RESULT: FAIL`、EXIT=1；恢复规则 → 全 `SLOW(expected)`、`RESULT: PASS`、EXIT=0。

## 三、`test_pq_simd` 的 AVX2/AVX-512VL 门控缺失（D-489）

现象：矩阵 14 个 x86 cell 报 `SIGILL(unexpected)`。
根因链（gdb 抓到的 trap 点：`keccakf_x4_avx512vl+129: vmovdqa64 0x320(%rsp),%ymm25`）：
1. `tests/pq/test_pq_simd.c` 的 `pq_simd_keccak_x4_tiers` **无条件直接调用**
   `aead_pq_keccakf1600_x4_avx512vl()`（EVEX 编码的 256 位形式）。
2. qemu 的 Haswell/Skylake/`max` 模型 **CPUID 报 avx512vl=0**（实测探针），
   所以库的 `aead_cpu_has(AEAD_CPU_AVX512F|AVX512VL)` 为 0，派发选 tier 1（AVX2）——
   但**测试绕过了派发**，直接调用 VL 内核 ⇒ 非法指令。
3. 同一测试还缺 AVX2 门控：qemu64/Nehalem 无 AVX，直接调 AVX2 内核同样 trap。

修法：
- 测试加 `AEAD_CPU_AVX2` 前置（与同文件其他 SIMD 测试一致），无 AVX2 时 skip；
- VL 内核的直调包进 `aead_cpu_has(AEAD_CPU_AVX512F | AEAD_CPU_AVX512VL)` 条件；
- 派发调用保持无条件（它自己按 CPU 选 TU，正是被测对象）。

**验证**：原生（avx512vl=1、tier=2）**9/9 全过**且 VL 内核真被执行；qemu64/Haswell/max
均 0（无 trap）。**变异测试**：删 AVX2 门控 → qemu64 EXIT=132；删 VL 门控 →
Haswell EXIT=132；还原后 native/qemu64/Haswell/max 全 0。

**放弃 expect 豁免**：给 `max` 加 SIGILL 规则会掩盖真机 AVX-512VL 的回归
（项目规则 D-243），所以先修测试门控，而不是豁免。

## 四、矩阵的 test 发现把**源码文件**当成测试（D-490）

`--only test_pq_simd` 时矩阵把 `test_pq_simd.c`（构建树里的源码）也收进用例，
报 `FAIL(1)`——它根本不是可执行文件。根因：`collect_tests()` 只按
`-name 'test_*' -o -name '*_test'` + `-perm -u+x` 过滤，源码文件若可执行就会被收进。
修法：加后缀排除（`.c/.h/.inc/.py`）**并**要求文件头是 ELF magic（`\x7fELF`），
双重保证只收真正的可执行文件。变异：`--list` 中 `test_pq_simd.c` 计数从 1 → 0。

## 五、副作用复核

- `test_pq_simd` 重建 **0 warning / 0 error**（C0）。
- 原生 `test_pq_simd` 9/9（VL 内核仍在跑，不是空转）。
- `build/wsl-release-native` 已重跑 **124/124**，树覆盖门禁 **0 GAP**。
- 待：完整 `qemu-matrix.sh`（soft,auto）复跑确认全绿。

## 未验证

- 完整矩阵复跑尚未结束（本轮报告基于分阶段取证）。
- `aead_openssl_diff` 的 190–202 s 是本机实测；换更快的机器可能不再超时，
  但 SLOW 规则不会因此变错（它只豁免超时）。
- 矩阵对 `build/wsl-release-native-shipped`（0 测试）的 NOTESTS 判定未受影响。

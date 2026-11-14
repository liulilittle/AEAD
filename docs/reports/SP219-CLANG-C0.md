# SP219 — clang 腿的 C0 从来没绿过：9 个源文件 + 2 个测试的编译期缺陷

**日期：** 2026-11-08
**主机：** AMD Ryzen 9 7945HX，clang 18.1.3 / gcc 13.3.0
**触发：** SP218 之后跑 `scripts/build-all.sh --quick`，`clang release native` 阶段失败。

## 发现

`build-all.sh` 把 clang 当成正式阶段（`CMakeLists.txt:253` 起 GCC/clang 共用
`-Wall -Wextra -Wpedantic -Werror -Wshadow -Wconversion -Wsign-conversion -Wcast-align
-Wstrict-prototypes -Wmissing-prototypes`），但这条腿在本 checkout 上从未绿过：
出错文件的时间戳全部是 2026-11-03 12:49（整棵树检出的时刻），说明是原状缺陷，
不是近期改动引入。

clang 独有的四类诊断（GCC 都不报或报得更轻）：

| 类别 | 位置 | 数量 |
| --- | --- | --- |
| `-Wunused-function` | `src/x86/aesni_seed.c` 的 `seed_s0`/`seed_s1` | 2 |
| `-Wsign-conversion` + `-Wnewline-eof` | `src/x86/camellia_gfni512.c` | 3 |
| `-Wnewline-eof` | `idea_avx2.c`、`idea_avx512.c`、`rc2_avx2.c`、`rc4_avx2.c`、`rc2_body.inc`、`seed_gfni_body.inc` | 7 |
| `-Wcast-align` | `md5_avx2.c`(12)、`sm3_avx2.c`(2)、`seed_gfni_body.inc`(2) | 16 |
| 立即数非常量 | `rc2_body.inc:149,161,163` | 3 |

## 修法（全部最小改动）

1. **`seed_s0`/`seed_s1`**：它们是 S0/S1 的可执行参考（`S0 = POST1(AES(PRE(x)))`），
   `seed_g()` 已把 PRE/AESENCLAST/POST 融合，故从不调用。不删除（C7），
   加可移植标注 `SEED_MAYBE_UNUSED`（GCC/clang 用 `__attribute__((unused))`，
   其它编译器为空；MSVC 只有 `/W4`，不 `/WX`）。
2. **`cam_rotl8` 的移位立即数**：GCC 的 `immintrin.h` 把 `_mm512_slli_epi16`
   的移位量声明为 `int`，clang 声明为 `unsigned int`，而两边都开 `-Wsign-conversion
   -Werror`。**没有单一写法能同时满足**：写 `unsigned` 断 GCC，写 `int` 断 clang。
   用 `CAM_SLLI16`/`CAM_SRLI16` 宏按编译器分别给类型。调用点全是字面量，
   立即数仍是编译期常量。
3. **缺文件末尾换行**：6 个文件补 `\n`（`-Wnewline-eof`）。
4. **`-Wcast-align`（16 处）**：这些位置用的都是 `_mm256_loadu_si256` /
   `_mm256_storeu_si256`（非对齐版本），行为本来正确，只是指针**转型**触发告警。
   统一改为经 `void *` 中转：`(const __m256i *)(const void *)expr`。零 codegen 变化。
5. **`rc2b_splice` / `rc2b_slice` 的 lane 下标**：clang 即使在内联函数内部也要求
   intrinsic 的立即数为常量（D-439 的同一类）。RC2_GROUPS 在 AVX-512 配置下是 4，
   把三次 insert 展开；slice 改成按 g 分支的 switch。AVX2 路径同样改为字面量 0/1。

## 测试侧两处（不是编译错误，是"clang 下必然失败"）

- **`tests/x86/test_gcm_fused_spills.c`**：该测试用 `AEAD_CC` 重新编译内核统计
  zmm 溢出，结果天然依赖编译器。GCC 基线 63，clang 实测 **137**（380 条 zmm 指令），
  用 GCC 常量必然失败。改为 `SPILL_CEILING` 按编译器取值（clang 137，GCC 63），
  保持"不许变差"的守卫，而不是跳过测试。
- **`tests/modes/test_constant_time.c`**：`harness_self_comparison_is_clean` 在
  clang 树下 **3/3 确定性失败**、gcc **3/3 通过**。数据表明是**测量顺序偏差**：
  两个槽位测同一 buffer，第二个执行的槽位系统性慢约 0.6%
  （mean 18.3/18.5、17.3/17.4、17.0/17.1）。修法是交替槽位顺序
  （`CT_INNER` 为偶数，两槽位各得一半"先执行"位置）抵消偏差，**不是**放宽阈值。
  为此抽出 `ct_time_self_batch(int *sink)` 让两槽位工作量逐字相同。

## 验证

- clang 构建：**0 error / 0 warning**（`build-wsl.sh release native --compiler clang`）。
- clang 树 ctest：**121/121 passed**（1 项 `perf_relative_baseline` 合法跳过：CPU/指纹不匹配）。
- gcc `build-deliver`：**121/121**；gcc `build-deliver-asio`：**120/120**。
- 性能门禁 `SUMMARY: PASS`，负控 **3/3** 重新通过；性能 7 pass + 1 known-gap。
- `assert-floor-headroom.py build/perf-floor-gate/REPORT.md` → `RESULT: PASS`
  （指纹与当前树一致）。

**变异测试**（4 个，每个把一处修复改回去，单目标重编必须失败）：

| 变异 | 目标 | 结果 |
| --- | --- | --- |
| `CAM_SLLI16` 改回裸 `unsigned` 写法 | gcc `camellia_gfni512.c.o` | RED（sign-conversion） |
| 删掉文件末尾换行 | clang `idea_avx2.c.o` | RED（newline-eof） |
| 去掉 `SEED_MAYBE_UNUSED` | clang `aesni_seed.c.o` | RED（unused-function） |
| RC2 lane 下标改回变量 | clang `rc2_avx512.c.o` | RED（immediate 非常量） |

恢复后 4/4 目标重新编译成功（`MUTATION RESULT: PASS`）。

## 过程中的两处自伤（如实记录）

1. **只在 clang 树上验证就宣布修好**：`camellia` 的 `unsigned` 写法通过了 clang 构建，
   却破坏了 GCC 构建。它没有当场暴露，而是在下一次性能门禁的**三个负控**里表现为
   `mutation did not compile` —— 因为那是改动后第一次 GCC 编译。教训：一处改动的
   验证必须覆盖**全部**受支持的编译器，否则"修好"只是半边。
2. **变异脚本的恢复基线取自修复前**：脚本用 `.sp219-after` 快照恢复，而该快照是
   round 7 开始时（修复前）拍的，于是"恢复"把 camellia 和 rc2 写回了坏版本，
   造成两棵树双双编译失败。修复：先重建 `.final` 基线（当前正确状态），再重跑变异。
   变异脚本必须**先固化当前基线、再改坏**，且收尾用 sha256 校验基线。

## 残余（未验证 / 未覆盖）

- 其余 clang 阶段（aarch64-clang 交叉）未跑；`scripts/build-all.sh` 里它是可选阶段。
- MSVC 腿未在本机验证（无 cl.exe）；`SEED_MAYBE_UNUSED` 在 MSVC 下展开为空，
  `/W4` 是否报 C4505 **未验证**。
- `SPILL_CEILING=137` 是 clang 18.1.3 在本机的实测值，换 clang 版本需重测
  （与 GCC 的 63 同一性质：都是"不许变差"的实测上界）。

## 复现

```
bash scripts/build-wsl.sh release native --compiler clang
cd build/wsl-release-native-clang && ctest -j8
python3 .opencode/tmp/sp219_mut2.py
bash scripts/perf-floor-gate.sh --build-dir build-deliver --allow-known-gap
```

# SP229 — Debug 构建长期红色：三处缺陷与修复

## 动机

清点全部构建树的 `LastTest.log` 时间，发现 `build-ssl3-debug`、`build-ssl3-san`、
`build-c0-debug` 三棵 **Debug** 树的最后一次运行都停在 10-28，落后于 SP219–SP228
的全部源码改动。重建后逐一执行，暴露三个真实缺陷。

## 缺陷一：GCC 13 头文件伪告警让 Debug 根本编不过

`build-ssl3-debug` 重建直接失败：

```
src/x86/rc2_body.inc:194:14: error: signed conversion from 'short unsigned int'
  to 'short int' changes value from '65535' to '-1' [-Werror=sign-conversion]
```

定位：告警源自 **GCC 13 自己的 `<avx512fintrin.h>`**——

```c
_mm512_i32gather_epi32 (__m512i __index, void const *__addr, int __scale)
{
  __mmask16 __mask = 0xFFFF;              /* <- 65535 */
  return (__m512i) __builtin_ia32_gathersiv16si (..., __mask, __scale);
}
```

最小复现（与项目代码无关）：

| 优化级别 | 结果 |
|---|---|
| `-O0` | **WARN**（同一告警） |
| `-O1` / `-O2` / `-O3` | CLEAN |

即：这是编译器头文件在 `-O0` 下的伪告警，与调用方无关。Debug 构建是 `-O0`
（`AEAD_GCM_OPT_FLAGS` 与 `CMAKE_C_FLAGS_DEBUG` 都不含 `-O`），所以 Release 树
从不触发。

**修复**：只对包含 `rc2_body.inc` 的两个 TU（`rc2_avx512.c`、`rc2_wide_avx2.c`）
在 **Debug 构建**下追加 `-Wno-sign-conversion`。Release/RelWithDebInfo 不受影响
（该告警在 -O3 下不可能触发，因此 Release 仍保留完整的 sign-conversion 检查）。

## 缺陷二（顺带发现的潜伏陷阱）：`set_source_files_properties` 是**替换**不是追加

我第一版修复直接写：

```cmake
set_source_files_properties("${_gw}" PROPERTIES COMPILE_OPTIONS "-Wno-sign-conversion")
```

结果 Debug 树冒出 35 条新错误——`-mavx512f` 等 **ISA 选项被整批抹掉**：

```
rc2_body.inc:143: error: AVX vector return without AVX enabled changes the ABI [-Werror=psabi]
rc2_body.inc:192: error: AVX512F vector return without AVX512F enabled ...
tmmintrin.h:136: error: inlining failed ... target specific option mismatch
```

既有代码里**同一陷阱已存在**：SP4 抑制块
（`aead_ocb.c` / `rsa_soft.c` 的 `-Wno-stringop-overflow`）也会抹掉这两个文件的
`COMPILE_OPTIONS`。今天无害（它们本来没有 per-file ISA 选项），但一旦有人给它
们加 ISA 选项就会静默丢失。

**修复**：新增 `aead_append_file_option()`（读出现值再追加），两处都改用它。
`verify-isa-flags.sh` 重跑 **PASS**，证明 per-file ISA 选项仍然生效。

## 缺陷三：Debug 树即使编过也是红的——两处断言的是**优化后**对象的性质

`build-ssl3-debug` 修好编译后 124 项里 2 项失败：

| 用例 | 断言 | -O0 实测 |
|---|---|---|
| `gcm_fused_spills` | `total > 300 && total < 800`（zmm 指令数）、`spills <= 63` | **1369** 条指令 / **912** 次 spill |
| `bench_basis` | `ratio < 1.0`（整调用快于 OpenSSL） | -O0 下我方远慢于 OpenSSL |

`gcm_fused_spills` 的注释自己写明"库总是以 Release 构建"，但该前提在 Debug 树
不成立；`AEAD_GCM_OPT_FLAGS` 在 Debug 下就是 `CMAKE_C_FLAGS_DEBUG`（无 `-O`）。

**修复**：两处都加 `#if defined(__OPTIMIZE__)` 守卫——未优化时跳过这两条**性能/
优化器性质**的断言并打印原因；正确性断言（`verified == 1`、`whole_v > split_v`）
与指令计数仍照常执行与打印。

## 验证

| 树 | 构建 | 套件 |
|---|---|---|
| `build-ssl3-debug` | 0 error / 0 warning | **124/124**（原 2 失败） |
| `build-c0-debug` | 0 / 0 | **121/121** |
| `build-deliver` | 0 / 0 | **124/124** |
| `build/wsl-release-native` | 301/301 链接完成 | **124/124** |
| 7 棵 SP4 交叉树 | 全部 0 error / 0 warning | — |
| `verify-isa-flags.sh` | — | **RESULT: PASS** |

## 变异测试（双向）

把 `SPILL_CEILING` 从 63 改成 1（模拟"上限被收紧到必然失败"）：

```
Release (build-deliver)      rc=8 FAIL   ← 断言仍然存活、有牙齿
Debug   (build-ssl3-debug)   rc=0 PASS   ← 守卫正确跳过
恢复后两者均 rc=0
```

## 环境伪影

`build-ssl3-san`（Debug + ASAN，原生树）并行跑 124 项：9 项 `SIGHUP`
（`isa_dead_kernel_gate`/`doc_snippets`/`text_encoding`/`perf_floor_selftest`/
`soft_sm4`/`pq_mlkem`/`pq_simd`/`isa_compile_flags` 等），与 D-464 同型；
单独重跑取证见 `build/sp229-ssl3-san-individual.log`。

## 未验证

- `build-ssl3-san` 的 SIGHUP 集单独重跑尚未全部完成（ASAN+Debug 极慢）。
- MSVC 腿（无 cl.exe）。

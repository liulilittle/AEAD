# Test harness / 测试框架

Minimal, dependency-free C99 test framework used by every test executable in
this repository. 本仓库所有测试可执行文件使用的零依赖 C99 极简测试框架。

---

## 1. Quick start / 快速上手

```c
/* tests/modes/test_gcm.c */
#include "runner.h"
#include "hexio.h"

AEAD_TEST(gcm_roundtrip)                 /* registers automatically */
{
    unsigned char ct[32];
    unsigned char pt[32];
    /* ... */
    AEAD_CHECK_EQ_U64(aead_gcm_encrypt(ct, sizeof(ct), /* ... */), 0);
    AEAD_CHECK_EQ_MEM(pt, input, sizeof(input));   /* hex dump on failure */
}
```

Add the file to a `CMakeLists.txt` with the `aead_add_test()` helper:

```cmake
# tests/CMakeLists.txt (or a subdirectory)
aead_add_test(gcm modes/test_gcm.c)
```

`aead_add_test(<name> <sources>...)` creates `test_<name>`, links it against
`aead`, `aead_test_harness`, and registers it with CTest as test `<name>`.
`aead_add_test(<name> <sources>...)` 会创建 `test_<name>`，链接 `aead` 与
`aead_test_harness`，并以 `<name>` 注册到 CTest。

中文：新增测试文件后，只需在对应目录的 `CMakeLists.txt` 里加一行
`aead_add_test(<名字> <源文件>)`；不需要维护测试注册表，宏会在进程启动时
自动注册。

---

## 2. Available macros / 可用宏

| Macro / 宏 | Meaning / 含义 |
| --- | --- |
| `AEAD_TEST(name)` | Defines and auto-registers a test case. 定义并自动注册测试用例。 |
| `AEAD_CHECK(cond)` | Fails when `cond` is false. 条件为假时失败。 |
| `AEAD_CHECK_MSG(cond, msg)` | Same, with a message. 同上，附带消息。 |
| `AEAD_CHECK_EQ_MEM(a, b, len)` | Byte comparison; prints hex (first 64 bytes + length) on mismatch. 字节比较，失败时打印前 64 字节十六进制与长度。 |
| `AEAD_CHECK_EQ_U64(a, b)` | Integer comparison, prints both values. 整数比较，打印两侧取值。 |

Helpers in `aead_test_name()`, `aead_test_failures()` are available for
diagnostics. 诊断辅助函数：`aead_test_name()`、`aead_test_failures()`。

Checks never abort the test: every failing check is reported and the test
continues, so one run reports all problems. A test is failed if at least one
check failed. 检查不会中断测试，单次运行会报告全部失败点。

---

## 3. Command line / 命令行

```
test_<name> [--filter <substr>] [--verbose] [--list]
```

* `--filter <substr>` — run only tests whose name contains `substr`.
  只运行名字包含该子串的测试。
* `--verbose` — print every successful check plus the captured backend names.
  打印每个成功的检查与捕获到的后端名。
* `--list` — print registered test names and exit. 列出已注册测试后退出。

Exit status: `0` all selected tests passed, `1` at least one failed (or the
filter matched nothing), `2` bad usage / registry overflow.
退出码：`0` 全部通过；`1` 有失败或过滤后无匹配；`2` 用法错误/注册表溢出。

The registry holds up to `AEAD_TEST_MAX_CASES` (256) cases and never allocates.
注册表上限 256 个用例，不使用动态内存。

---

## 4. Environment variables / 环境变量

| Variable | Effect / 作用 |
| --- | --- |
| `AEAD_FORCE_BACKEND=<name>` | Passed through to the library. The harness only reads it (`aead_test_forced_backend()`) and prints it in the header; the library itself must honour it (typically in its dispatch code) and report the choice through `aead_backend_report()`. 透传给被测库：harness 只读取并打印，真正的后端强制由库的分发逻辑实现。 |
| `AEAD_TEST_SEED=<u64>` | Seed for the deterministic PRNG used by differential/fuzz-style tests. Default `0x5eed1234`. 确定性 PRNG 种子，默认 `0x5eed1234`。 |
| `AEAD_TEST_VERBOSE=1` | Same as `--verbose`. 等同 `--verbose`。 |

Example / 示例：

```bash
AEAD_FORCE_BACKEND=soft AEAD_TEST_VERBOSE=1 ./test_smoke --filter gcm
AEAD_TEST_SEED=0xdeadbeef ./test_smoke
```

`AEAD_FORCE_BACKEND` is intentionally not interpreted by the harness. This
keeps the harness free of any knowledge about backend names, so adding a new
backend never requires touching test infrastructure.
`AEAD_FORCE_BACKEND` 刻意不由 harness 解释，新增后端无需改动测试基础设施。

---

## 5. Hex, PRNG and cycles / 十六进制、PRNG 与周期计数

`hexio.h` provides:

* `aead_hex_encode/decode` — strict, no whitespace, even length required.
* `aead_hex_trunc_n(data, len, max)` — 4 rotating static buffers, max 64 bytes,
  appends `...` when truncated. Never allocates.
* `aead_prng` — xoshiro256\*\* seeded by splitmix64; identical streams for
  identical seeds on every architecture (use it for reproducible differential
  tests against a reference implementation).
* `aead_cycles_now()` — `RDTSC` on x86, `CNTVCT_EL0` on AArch64, `0` elsewhere.
  Guarded by `aead_cycles_available()`; never use it for correctness, only for
  relative timing.

中文：`aead_prng` 在各架构上对同一种子产生完全相同的字节流，可用于与参考实现
做可复现差分测试。周期计数仅用于相对计时，不得用于正确性判断。

---

## 6. Backend reporting / 后端上报

The harness provides the **strong** definition of

```c
void aead_backend_report(const char *name);
```

so the library can define it **weak** and call it from its dispatch code:

```c
/* src/core/dispatch.c -- library side */
#include "backend_log.h"   /* test-only header, included via tests/harness */

void aead_select_backend(void)
{
    /* ... choose ... */
    AEAD_BACKEND_REPORT("soft");       /* compiles to a no-op outside AEAD_TESTING */
}
```

Rules / 规则:

1. **Do not add this declaration to the public headers under `include/`.**
   不要把它放进 `include/` 的公共头文件。
2. In library sources, include `tests/harness/backend_log.h`; the root
   `CMakeLists.txt` adds that include directory and defines `AEAD_TESTING=1`
   for the library target when `AEAD_BUILD_TESTS=ON` (GCC/Clang only).
   库源码包含 `tests/harness/backend_log.h`；根 CMake 在开启测试且使用
   GCC/Clang 时会为该目标添加包含路径与 `AEAD_TESTING=1`。
3. Prefer `AEAD_BACKEND_REPORT("name")`, which expands to nothing when
   `AEAD_TESTING` is undefined, so release builds carry no cost.
   推荐使用 `AEAD_BACKEND_REPORT`，非测试构建下展开为空，零开销。
4. MSVC has no weak symbols, so the library must not define
   `aead_backend_report()` at all. The harness always provides it, and the
   library only calls it. Guard the definition with
   `#if defined(__GNUC__) || defined(__clang__)`.
   MSVC 无弱符号：库侧不得定义该符号，只调用；harness 始终提供定义。
5. Call it once per selected path, not per block. The harness deduplicates
   names and counts calls (`aead_backend_calls()`).
   每条被选中的路径调用一次即可，harness 会去重并统计调用次数。

### 6.1 Hard gate: step 3 of `qemu-verify-backend.sh` / 硬门禁

`scripts/qemu-verify-backend.sh` step 3 is a **hard gate**, not a warning:

| Situation | Verdict |
| --- | --- |
| `AEAD_FORCE_BACKEND=soft` and the report contains `[soft]` / `[soft-c]` / `[portable]` | PASS |
| `AEAD_FORCE_BACKEND=soft` but the report names another backend | **FAIL** |
| No `backend calls=` line at all (hook missing or not compiled with `AEAD_TESTING`) | **FAIL** |
| Any of the above, with `--allow-missing-backend-report` | PASS **with a loud exemption banner** |

The default is FAIL on purpose: a missing report means the backend choice is
unverified, and a warning would silently rot. The exemption flag exists only so
the build can stay green while the dispatcher hook is being implemented; it
prints

```
*****************************************************************
* EXEMPTION ACTIVE: --allow-missing-backend-report was passed. *
* The backend gate did NOT pass; it was explicitly waived.     *
* Remove this flag once the library reports its backend.       *
*****************************************************************
WARNING: backend selection is UNVERIFIED for this run
```

and the final summary line reads `backend gate WAIVED by
--allow-missing-backend-report (step 3)` instead of `backend gate passed`.
`scripts/build-all.sh` currently uses the flag (the library has no hook yet) and
prints a note about it; remove the flag from that script as soon as
`aead_backend_report()` is called.

`scripts/backend-gate-selftest.sh` proves all four rows of the table above, so
the gate cannot regress unnoticed.

`scripts/qemu-verify-backend.sh` 第 3 步是**硬门禁**：`AEAD_FORCE_BACKEND=soft`
时未上报 soft 后端即 FAIL，默认绝不静默通过。`--allow-missing-backend-report`
仅用于钩子实现期间的临时豁免，会打印醒目横幅，且汇总行明确标注 `WAIVED`。
`scripts/backend-gate-selftest.sh` 对四种情形逐一做了红绿验证。

### 6.2 Forced backend x CPU matrix / 强制后端 × CPU 矩阵

`scripts/qemu-matrix.sh` runs every (test, CPU) pair once per
`AEAD_FORCE_BACKEND` value (`--backends`, default `soft,auto`). This is what
proves a hardware backend can never be selected on a CPU that lacks it.

`tests/qemu-matrix.expect` expresses the expectation with a third outcome type,
`REFUSED`:

```
<test-name-glob> <cpu>[,<cpu>...] [SIGILL|REFUSED] [backend=<b>[,<b>...]]
```

* `REFUSED` is satisfied by **either** a non-zero exit whose output mentions
  `AEAD_BACKEND_REFUSED` / refused / unavailable / unsupported
  (`REFUSED(refused)`), **or** exit 0 with a backend report naming a soft
  backend (`REFUSED(fallback)`). Anything else is `FAIL(REFUSED unmet)`.
* So the library may either refuse to start when a forced backend is
  unavailable, or fall back to soft — but it must say so. Silently ignoring
  `AEAD_FORCE_BACKEND` fails the matrix.

Example for a future AES-NI backend:

```
test_smoke  qemu64,Nehalem  REFUSED backend=aesni,vaes,avx512
```

`scripts/qemu-refused-selftest.sh` builds three probes (refuse / fall back /
silently ignore) and asserts the three verdicts, so the `REFUSED` logic is
itself tested.

矩阵对每个 (测试, CPU) 组合按 `--backends`（默认 `soft,auto`）各跑一次，用
`REFUSED` 期望类型表达"强制后端在不支持的 CPU 上必须拒绝启动或回退并上报"。
`scripts/qemu-refused-selftest.sh` 用三个探针验证三种判定。

---

## 7. Running under QEMU / 在 QEMU 下运行

```bash
# Native tests on seven x86-64 CPU models, once per forced backend
scripts/qemu-matrix.sh --only smoke --log build/qemu-matrix.log

# Restrict the backend dimension (faster, and the shape of a CI baseline run)
scripts/qemu-matrix.sh --only smoke --backends soft

# Add a specific backend to the gate
scripts/qemu-matrix.sh --backends soft,auto,aesni

# Cross-compiled aarch64 tests on four ARM CPU models
scripts/build-wsl.sh release aarch64
scripts/qemu-matrix.sh --only smoke

# Prove that no AES/AVX instruction executes on a baseline CPU
# (step 3 is a hard backend gate; see section 6.1)
scripts/qemu-verify-backend.sh

# Prove the scanner itself can detect AES/AVX (positive control)
scripts/verify-scanner-capability.sh
```

A test binary that legitimately requires an ISA extension is expected to trap
on CPUs that lack it. Declare those pairs in `tests/qemu-matrix.expect`:

```
test_aesni_gcm   qemu64,Nehalem
```

The matrix then reports `SIGILL(expected)` instead of a failure. Undeclared
traps are `SIGILL(unexpected)` and fail the run.
需要特定指令集的测试在缺失该指令的 CPU 上会触发 SIGILL；在
`tests/qemu-matrix.expect` 中声明后矩阵会显示 `SIGILL(expected)`，未声明的
陷入则判为失败。

The same file expresses backend expectations with `REFUSED`; see section 6.2.
同一文件用 `REFUSED` 表达后端期望，见 6.2 节。

---

## 8. Files / 文件清单

| File | Purpose / 用途 |
| --- | --- |
| `runner.h` / `runner.c` | Registry, checks, CLI, reporting. 注册、检查、命令行、报告。 |
| `hexio.h` / `hexio.c` | Hex, xoshiro256\*\* PRNG, cycle counter. 十六进制、PRNG、周期计数。 |
| `backend_log.h` / `backend_log.c` | Backend capture hook. 后端捕获钩子。 |
| `README.md` | This document. 本文档。 |

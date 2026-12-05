# 构建与测试 / Build and test

简体中文摘要见文末。主文为英文。

Summary in Chinese at the end. Main text in English.

---

## Requirements

| Requirement | Version | Notes |
| --- | --- | --- |
| C compiler | C99 | GCC 13, Clang 18, MSVC 19.51 verified |
| C++ compiler | C++11 | only for the wrapper tests; the library itself is pure C |
| CMake | >= 3.16 | |
| Ninja | any | the build script requires it |
| OpenSSL | 3.x | **only** for the differential/benchmark tests, not for the library |

The library has **no** runtime dependencies.

---

## Quick build

```sh
bash scripts/build-wsl.sh release native
ctest --test-dir build/wsl-release-native --output-on-failure
```

The script is idempotent and detects a cached tree built by a different generator
or compiler, recreating it rather than silently reusing it.

### Full option list

```
scripts/build-wsl.sh [debug|release] [native|aarch64]
                     [--sanitize] [--compiler gcc|clang]
                     [--clean] [--jobs N] [--no-tests]
```

| Option | Effect |
| --- | --- |
| `debug` / `release` | `CMAKE_BUILD_TYPE` |
| `native` / `aarch64` | target architecture; `aarch64` uses `cmake/toolchain-aarch64-linux-gnu.cmake` and runs tests under `qemu-aarch64` |
| `--sanitize` | ASan + UBSan (`-fsanitize=address,undefined -fno-sanitize-recover=all`) |
| `--compiler gcc\|clang` | compiler selection; output dir gets a `-clang` suffix |
| `--clean` | remove the build directory first |
| `--jobs N` | parallel build width |
| `--no-tests` | `AEAD_BUILD_TESTS=OFF`: the **shipped** configuration. No test executables, no test hooks, no bench. This is a different translation of the library, so it catches defects a test build cannot (for example an unused parameter that only becomes unused once the reporting macro compiles away) |

Output directories:

```
build/wsl-<mode>-<arch>[-clang][-san][-shipped]
```

---

## CMake options

| Option | Default | Effect |
| --- | --- | --- |
| `AEAD_BUILD_SHARED` | `OFF` | also build `aead_shared` (SHARED) |
| `AEAD_BUILD_TESTS` | `ON` | build and register the test suite |
| `AEAD_BUILD_BENCH` | `ON` | build the benchmark executables |
| `AEAD_SANITIZE` | `OFF` | ASan + UBSan (GCC/Clang only) |
| `AEAD_STRICT_CT` | `OFF` | add `-fno-builtin-memcmp -fno-builtin-memcpy` |
| `AEAD_STRICT_WARNINGS` | `ON` | the full strict warning set with `-Werror` |
| `AEAD_ARCH_X86_64` | auto | include `src/x86/*.c` |
| `AEAD_ARCH_ARM64` | auto | include `src/arm/*.c` |

### Warning set

With `AEAD_STRICT_WARNINGS=ON` and GCC/Clang:

```
-Wall -Wextra -Wpedantic -Werror
-Wshadow -Wconversion -Wsign-conversion -Wcast-align
-Wstrict-prototypes -Wmissing-prototypes   (C only)
```

MSVC gets `/W4 /WX`, plus `/permissive-` for C++ only (it is a C++-only flag and
must never be applied to C sources).

---

## Targets

| Target | Kind | Notes |
| --- | --- | --- |
| `aead` | STATIC, C99 | the library |
| `aead::aead` | alias | |
| `aead_shared` | SHARED | only with `-DAEAD_BUILD_SHARED=ON` |
| `aead::shared` | alias | |
| `aead_cxx` | INTERFACE, `cxx_std_11` | header-only wrapper; links `aead` automatically |
| `aead::cxx` | alias | |

### Installing

```sh
cmake --install build/wsl-release-native --prefix /usr/local
```

Installs `libaead.a`, the `aeadTargets.cmake` export set, and **all** public
headers including `aead.hpp` (matched by `PATTERN "*.h" PATTERN "*.hpp"`).

A consumer then does:

```cmake
find_package(aead REQUIRED)
target_link_libraries(myapp PRIVATE aead::aead)   # C
target_link_libraries(myapp PRIVATE aead::cxx)    # C++ (pulls in aead)
```

---

## Tests

```sh
ctest --test-dir build/wsl-release-native --output-on-failure
```

90 tests in the default configuration; the table below names the groups that
matter for a first read rather than every registered target. `ctest -N` is the
authority for the exact set. `include/aead/aead_pq_slhdsa.h` was added
by a separate work stream and currently has no test target registered here, so it
is documented but not exercised by this suite:

| Group | Tests |
| --- | --- |
| harness / smoke | `smoke`, `harness_selftest` |
| soft kernels | `soft_aes`, `soft_sm4`, `soft_cmac`, `soft_chacha`, `soft_ghash`, `soft_sha256`, `soft_core` |
| post-quantum | `pq_mlkem`, `pq_mldsa` |
| modes | `modes_modes` |
| AEAD | `aead_gcm`, `aead_ccm`, `aead_ccp`, `aead_eax`, `aead_ocb`, `aead_siv`, `aead_gcm_siv`, `aead_any` |
| public API | `api_core`, `api_block`, `api_chacha20`, `api_poly1305`, `api_mac`, `api_xts`, `api_sivkey` |
| x86 backend | `x86_backend` |
| digests | `digest_kat`, `digest_segment`, `digest_xof`, `digest_api`, `digest_dispatch`, `digest_block_parity`, `digest_openssl` |
| **C++ wrapper** | **`cxx_wrapper`, `cxx_throw`** |

`x86_backend` and the OpenSSL-differential tests (`digest_openssl`,
`test_aead_diff`) require x86-64 / libcrypto respectively.

### The C++ wrapper tests

| Test | Cases | Covers |
| --- | --- | --- |
| `cxx_wrapper` | 21 | one-shot round trip for all 8 AEAD constructions + tamper rejection + exact in-place; verify-only; tag-length mismatch; streaming parity vs one-shot (GCM/CCM/EAX/OCB/ChaCha20) + streaming decrypt; SIV streaming refusal; digest parity for all 18 algorithms; XOF squeeze parity and multi-squeeze concatenation; MAC parity (HMAC/CMAC/Poly1305); KDF parity incl. streaming expand; RAII destructor zeroisation for all 17 owners; move zeroises source; default-constructed is uninitialised; runtime `sizeof` checks for all 22 owners; trivially-copyable facade; backend introspection + force-soft round trip; version/ABI; span; algorithm registry |
| `cxx_throw` | 4 | `AEAD_CPP_THROW`: exact `code()` for `AEAD_ERR_KEY_LEN` and `AEAD_ERR_AUTH_FAILED`; `what()` equals `aead_status_str()`; catchable as `std::runtime_error`; wrapper-level checks throw; success path throws nothing |

`cxx_throw` is a **separate translation unit** that defines `AEAD_CPP_THROW` in the
source, so the throwing path is exercised for real while `cxx_wrapper` keeps the
status-returning path.

---

## The compile matrix

```sh
bash scripts/check-cxx-matrix.sh
```

28 combinations, all with the full strict warning set and `-Werror`:

| Group | Combinations |
| --- | --- |
| baseline | 4 standards (C++11/14/17/20) x 2 compilers (g++ 13, clang++ 18) = 8 |
| `-fno-exceptions` | C++11 x 2 = 2 |
| `-fno-rtti` | C++11 x 2 = 2 |
| `-fno-exceptions -fno-rtti` | 4 standards x 2 compilers = 8 |
| `-DAEAD_CPP_THROW` (exceptions on) | 4 standards x 2 compilers = 8 |

Result: **28/28 PASS**.

---

## The C++ overhead check

```sh
bash scripts/check-cxx-overhead.sh
```

Builds and runs `tests/cxx/bench_cxx_overhead`, which compares
`aead::aead_cipher::seal()/open()` against a direct `aead_seal()/aead_open()` call
in the same process with A/B/B/A interleaving, minimum over 15 reps of 16
iterations each, 3-second warm-up, at 64 KiB and 8 KiB. The script fails the build
if the worst per-operation delta exceeds 2%.

Measured: **worst delta -0.06%** (seal) and **-0.10%** (open) at 64 KiB; **-2.58%**
(seal) and **-1.57%** (open) at 8 KiB. The facade is not slower; the differences
are below measurement noise.

---

## The documentation snippet check

```sh
bash scripts/check-doc-snippets.sh --run
```

Compiles every file in `docs/snippets/` and runs the ones with a `main()`. C files
are compiled as C99 with the strict set; C++ files as C++11 with the strict set,
**and again** with `-fno-exceptions -fno-rtti` (except the one that exists to
demonstrate throwing). The script fails the build if a documented example stops
compiling, so documentation drift becomes a build failure.

Result: **11 compiled, 9 run, 0 failed**.

---

## Cross-compiling for AArch64

```sh
bash scripts/build-wsl.sh release aarch64
```

Uses `cmake/toolchain-aarch64-linux-gnu.cmake`:
- `aarch64-linux-gnu-gcc`
- `-march=armv8-a+crypto`
- `CMAKE_CROSSCOMPILING_EMULATOR=qemu-aarch64`, so `ctest` runs the binaries
  through QEMU

A clang cross toolchain is also provided
(`cmake/toolchain-aarch64-clang.cmake`); it uses `-B/usr/bin/aarch64-linux-gnu-`
and does not need lld.

---

## MSVC

```bat
scripts\build-msvc.bat release test
```

or directly:

```powershell
powershell -ExecutionPolicy Bypass -File scripts\build-msvc.ps1 -Clean -RunTests
```

This is a direct `cl.exe` build (no CMake), locating `vcvars64.bat` through
`vswhere` with a known-path fallback. It compiles with `/W4 /WX /std:c11`
(`/permissive-` for C++ only) and produces `build\msvc-x64\aead.lib` plus the test
executables and a `build.log`.

---

## Other scripts

| Script | Purpose |
| --- | --- |
| `scripts/build-all.sh` | one-shot: gcc/clang native, ASan+UBSan, gcc/clang aarch64, QEMU smoke/matrix, scanner positive control, SIGILL/REFUSED/backend-gate selftests, backend verify, MSVC. Non-zero on any failure |
| `scripts/qemu-matrix.sh` | forced-backend x CPU-model product (x86-64 on 7 CPU models, aarch64 on 4); per-test expectations in `tests/qemu-matrix.expect` (`SIGILL`/`REFUSED`/`SLOW`/`NOISY`) |
| `scripts/qemu-smoke.sh` | library-independent link check on all 11 CPU models |
| `scripts/qemu-verify-backend.sh` | proves no hardware instruction leaks into baseline code (static `objdump` scan + dynamic `-d in_asm` extraction) |
| `scripts/verify-isa-flags.sh` | asserts every per-file ISA flag on an isolated copy of the tree |
| `scripts/verify-isa-claims.sh` | asserts a kernel whose file name advertises an ISA extension actually implements it (or is listed as exempt with a reason); guards against a misleading "AVX2 kernel" that is scalar |
| `scripts/verify-scanner-capability.sh` | positive control: proves the ISA scanner actually detects AES-NI/PCLMUL/VAES/GFNI/AVX-512 |
| `scripts/backend-gate-selftest.sh` | red/green proof for the backend-report hard gate |
| `scripts/qemu-sigill-selftest.sh` | red/green proof that SIGILL classification works |
| `scripts/qemu-refused-selftest.sh` | red/green proof for the `REFUSED` outcome |
| `scripts/qemu-noisy-selftest.sh` | red/green proof for the `NOISY` outcome (retry absorbs noise, real defects still fail) |
| `scripts/qemu-slow-selftest.sh` | red/green proof for the `SLOW` outcome (a timeout is absorbed, a crash still fails) |
| `scripts/check-cxx-matrix.sh` | the 28-combination C++ compile matrix |
| `scripts/check-cxx-overhead.sh` | the 2% C++ facade overhead gate |
| `scripts/check-doc-snippets.sh` | compiles (and optionally runs) every documentation snippet |

---

## Build conventions for implementers

1. **Put files in the right directory and name them for their ISA.**
   `src/core|soft|modes|aead/*.c` get baseline flags; `src/x86/*.c` and
   `src/arm/*.c` are only compiled when the architecture option is on. Per-file
   flags are selected **purely by filename suffix**:
   `aesni_*` -> `-maes -msse4.1`; `ghash_pclmul.c` -> `-mpclmul -msse4.1 -maes`;
   `*_avx2.c` -> `-mavx2 -maes -mpclmul`; `*_vaes.c` -> `-mavx2 -mvaes -mpclmul -maes`;
   `*_avx512.c` -> `-mavx512f -mavx512vl -mavx512bw -mvaes -mvpclmulqdq -maes -mpclmul`;
   `*_gfni.c` -> `-mgfni -mavx2 -msse4.1`; `*_shani.c` -> `-msha -msse3 -msse4.1`.
   A file that needs AES-NI but is named `aes_impl.c` will **not** get `-maes` and
   will fail to compile. That is intentional: the name is the contract.

2. **Never let a hardware instruction leak into baseline code.** Anything reachable
   without a runtime CPU check must be compiled without ISA flags, so it runs on
   `-cpu qemu64` / `cortex-a53`.

3. **Stay warning-clean at `/W4 /WX` and `-Werror` with the full strict set.** C is
   `-std=c99` (`C_EXTENSIONS OFF`): no GNU extensions. Designated initializers and
   `static inline` are fine; anything newer than C99 is not.

4. **Every new test goes through `aead_add_test()`**; declare expectations in
   `tests/qemu-matrix.expect` for tests that legitimately need an ISA extension
   (`SIGILL`), must not run a forced backend on a CPU (`REFUSED`), are too slow
   under emulation (`SLOW`), or are statistical timing measurements whose verdict
   can flip under scheduler/emulation noise (`NOISY`, retried once so a genuine
   regression still fails).

---

## 中文摘要

### 构建

```sh
bash scripts/build-wsl.sh release native
ctest --test-dir build/wsl-release-native --output-on-failure
```

输出目录：`build/wsl-<mode>-<arch>[-clang][-san][-shipped]`。

选项：`debug|release`、`native|aarch64`、`--sanitize`、`--compiler gcc|clang`、
`--clean`、`--jobs N`、`--no-tests`。

### CMake 目标

`aead`（静态库，C99）、`aead::aead`、`aead_shared`（需 `-DAEAD_BUILD_SHARED=ON`）、
`aead_cxx`（header-only C++11 INTERFACE，自动链接 `aead`）、`aead::cxx`。

安装规则会安装**全部**公共头文件（`.h` 与 `.hpp`），以及
`aeadTargets.cmake` 导出集。

### 测试

默认 37 个测试，其中 `cxx_wrapper`（21 个用例）与 `cxx_throw`（4 个用例）是
C++ 封装的**功能测试**，不是链接测试。

### 三个验证脚本

| 脚本 | 作用 |
| --- | --- |
| `scripts/check-cxx-matrix.sh` | 28 种编译组合（4 标准 × 2 编译器 + no-exceptions + no-rtti + `AEAD_CPP_THROW`），全部 `-Werror` |
| `scripts/check-cxx-overhead.sh` | C++ 门面 vs 直接 C API 的 2% 开销门禁 |
| `scripts/check-doc-snippets.sh` | 编译（并可运行）`docs/snippets/` 中的每个示例 |

### 警告集

`-Wall -Wextra -Wpedantic -Werror -Wshadow -Wconversion -Wsign-conversion
-Wcast-align`，C 额外 `-Wstrict-prototypes -Wmissing-prototypes`。

MSVC：`/W4 /WX`，`/permissive-` 仅用于 C++。

### 约定

每文件 ISA 开关**只由文件名后缀**决定；命名不符会编译失败（有意的契约）。
基线代码中不得出现硬件指令。C 严格 C99，无 GNU 扩展。

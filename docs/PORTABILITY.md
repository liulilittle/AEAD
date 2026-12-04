# 跨平台与端序保证 / Portability and endianness

简体中文摘要见文末。主文为英文。

Summary in Chinese at the end. Main text in English.

---

## 1. Supported platforms

| Platform | Compiler | Status | How verified |
| --- | --- | --- | --- |
| x86-64 Linux | GCC 13.3 | tested | native `ctest`, 90/90 |
| x86-64 Linux | Clang 18.1 | tested | native `ctest`, 90/90 + `check-cxx-matrix.sh` |
| x86-64 Windows | MSVC 19.51 | tested | `/W4 /WX`, `scripts/build-msvc.ps1` |
| AArch64 Linux | GCC (cross) | tested | cross build + `qemu-aarch64`, 81/81 |
| AArch64 Linux | Clang (cross) | tested | cross build + `qemu-aarch64`, 81/81 |
| x86-64 under QEMU | GCC | tested | 7 CPU models x forced backends |
| s390x (big-endian) | GCC | tested (gate) | `scripts/build-s390x-endian.sh`, 61 pass + 8 skip |
| ARMv7 (arm-linux-gnueabihf) | GCC | tested | cross build + `qemu-arm`, 74/74 |
| RISC-V 64 | GCC | tested | cross build + `qemu-riscv64`, 70/70 |
| i686 (32-bit x86) | GCC | tested | cross build + `qemu-i386`, 68/68 |
| MIPS64 (big-endian, n64 ABI) | GCC | tested | cross build + `qemu-mips64`, 70/70 |

The cross-platform counts above exclude `pq_slhdsa`, which costs about 1e9
cycles per signature and does not finish under emulation; `tests/pq/CMakeLists.txt`
documents this and the s390x gate substitutes a cheaper big-endian variant.

Not tested: macOS, and other big-endian targets beyond s390x/MIPS64. The design
does not preclude them, but no claim is made.

Toolchains exist for loongarch64 and ppc64le, but **their cross compilers are
not installed in the CI image**; they are build-only-unverified until a
compiler is available.

---

## 2. Language and compiler requirements

### C: strict C99

```cmake
set(CMAKE_C_STANDARD 99)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)      # -std=c99, not -std=gnu99
```

No GNU extensions. Designated initializers and `static inline` are C99 and are
used; anything newer than C99 is not.

MSVC has no `/std:c99`; it is compiled as `/std:c11`, the closest available, and
**never** receives `/permissive-` (a C++-only flag).

### C++: C++11 minimum

`aead.hpp` requires C++11 and works through C++20. It is verified under:

| Flag set | Standards | Compilers |
| --- | --- | --- |
| baseline | C++11/14/17/20 | g++, clang++ |
| `-fno-exceptions` | C++11 | g++, clang++ |
| `-fno-rtti` | C++11 | g++, clang++ |
| both | C++11/14/17/20 | g++, clang++ |
| `-DAEAD_CPP_THROW` | C++11/14/17/20 | g++, clang++ |

28 combinations, all with `-Wall -Wextra -Wpedantic -Werror -Wshadow -Wconversion
-Wsign-conversion -Wcast-align`. **28/28 PASS.**

`std::string_view` is never required. `std::vector<uint8_t>` appears only in the
optional ML-KEM / ML-DSA convenience overloads; the buffer-taking overloads
allocate nothing.

---

## 3. Endianness

### 3.1 The guarantee

**Every context size and every byte of output is identical on little-endian and
big-endian hosts.** This is enforced by construction, not by testing alone:

- Public contexts contain **only** `uint8_t[N]` arrays and fixed-width scalars
  (`uint32_t`, `uint64_t`). No `long`, no `size_t` inside a context, no pointer.
- Every multi-byte value that crosses a byte boundary is read and written with an
  explicit helper, never by type punning:

```c
AEAD_INLINE uint32_t aead_load_be32(const uint8_t *p) {
    return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16)
         | ((uint32_t)p[2] << 8)  | (uint32_t)p[3];
}
AEAD_INLINE uint64_t aead_load_be64(const uint8_t *p) { ... }
```

There is no `memcpy` into a `uint32_t` followed by a shift, and no union punning.
Both are endian-dependent in ways that a single-platform test suite cannot catch.

- `AEAD_STATIC_ASSERT` checks every published size at compile time. The
  assertions below are the ones a caller can reproduce from the public headers
  alone; the offsets in the `aead_key` layout table are pinned the same way,
  against `AEAD_KEY_BYTES`:

```c
AEAD_STATIC_ASSERT(sizeof(struct aead_key) == AEAD_KEY_BYTES, key_bytes);
AEAD_STATIC_ASSERT(16u + AEAD_AES_RK_BYTES <= AEAD_KEY_BYTES, rk_fits);
```

### 3.2 Why the C++ wrapper inherits the guarantee

`aead.hpp` is a thin RAII layer: it embeds the C context by value and calls the C
functions. It performs no byte-order-dependent operation of its own. The
`static_assert(sizeof(wrapper) == AEAD_*_BYTES)` checks therefore also pin the
sizes on any target.

### 3.3 The one place endianness is user-visible

XTS's data-unit index is encoded **little-endian** into the 16-byte tweak value
(IEEE 1619 defines the tweak as the little-endian representation of the data unit
number). This is a property of the XTS specification, not of the host, so the same
`unit_idx` produces the same tweak on every platform.

### 3.4 Verification

`tests/api/test_be_kat.c` runs the known-answer vectors on a big-endian host.
`scripts/build-s390x-endian.sh` builds for s390x and runs that test under QEMU
(s390x is big-endian). This is the evidence for the claim above; the design
argument alone is not treated as sufficient.

---

## 4. Alignment

### 4.1 Contexts require alignment

| Context | Size | Required alignment |
| --- | --- | --- |
| `aead_key` | 384 | 64 |
| `aead_siv_key` | 832 | 64 |
| `aead_stream_ctx` | 448 | 64 |
| `aead_xts_ctx` | 896 | 64 |
| `aead_cmac_ctx` | 448 | 64 |
| `aead_ghash_ctx` | 320 | 64 |
| `aead_polyval_ctx` | 320 | 64 |
| `aead_chacha20_ctx` | 192 | 64 |
| `aead_poly1305_ctx` | 192 | 64 |
| `aead_gcm_stream` | 512 | 64 |
| `aead_ccm_stream` | 512 | 64 |
| `aead_eax_stream` | 576 | 64 |
| `aead_ocb_stream` | 576 | 64 |
| `aead_ccp_stream` | 256 | 64 |
| `aead_any_stream` | 576 | 64 |
| `aead_digest_ctx` | 512 | 64 |
| `aead_sha256_ctx` | 192 | 64 |
| `aead_hmac_sha256_ctx` | 448 | 64 |
| `aead_hkdf_sha256_ctx` | 576 | 64 |

Every context struct declares the alignment itself:

```c
typedef struct aead_key {
    AEAD_ALIGN(AEAD_KEY_ALIGN) uint8_t opaque[AEAD_KEY_BYTES];
} aead_key;
```

`AEAD_ALIGN(n)` maps to `__declspec(align(n))` on MSVC and
`__attribute__((aligned(n)))` on GCC/Clang. **Declaring a variable of the struct
type therefore gives you correct alignment automatically.** The requirement only
matters when you allocate raw bytes yourself:

```c
/* WRONG: alignment not guaranteed */
uint8_t raw[AEAD_KEY_BYTES];
aead_key *k = (aead_key *)raw;

/* RIGHT: declare the struct type */
aead_key k;

/* RIGHT: if you must use raw storage, align it */
AEAD_ALIGN(64) uint8_t raw[AEAD_KEY_BYTES];
```

`aead_ctx_align(kind)` returns the requirement at run time for diagnostics.

### 4.2 Data buffers require no alignment

**key, nonce, AAD, input, output and tag buffers need no alignment.** Every backend
uses unaligned loads for data. Only contexts are aligned. This is deliberate: it
removes a class of caller errors, and the cost of unaligned loads is negligible on
every supported microarchitecture.

### 4.3 Contexts are position-independent

Invariant I2: **no pointer inside a public context.** A context may be `memcpy`'d
to a new address and used there. This is what makes:

- `aead_stream_ctx` safe to embed in a larger struct,
- a context safe to move between threads by value,
- the C++ move constructor a `memcpy` plus a wipe of the source.

It is also why a context can be serialised to disk and restored, provided the ABI
version matches (checked by `aead_check_abi()` and by the per-context header).

---

## 5. Integer width assumptions

| Assumption | Where it is checked |
| --- | --- |
| `uint8_t` is exactly 8 bits | C99 guarantees it if the type exists; `AEAD_STATIC_ASSERT` on context sizes |
| `uint32_t` / `uint64_t` exist | required by C99 `<stdint.h>`; used unconditionally |
| `size_t` is at least 32 bits | every length is `size_t`; overflow is checked before use (`AEAD_ERR_LENGTH_LIMIT`) |
| `CHAR_BIT == 8` | implied by the byte-oriented API; a target with `CHAR_BIT != 8` is not supported |

**Context sizes are identical on ILP32, LP64 and LLP64** because contexts contain
only `uint8_t[N]` and fixed-width scalars. A `long`-based layout would differ
between LP64 (8 bytes) and LLP64 (4 bytes); the design avoids `long` entirely.

---

## 6. Feature detection portability

### 6.1 x86-64

CPUID plus `XGETBV`. **The AVX and AVX-512 bits include the OS-support check**: a
CPUID bit alone is not enough, `XGETBV` must confirm the OS saves YMM/ZMM state.
Otherwise an AVX instruction raises #UD. This is stated in the header because
omitting it crashes under some hypervisors.

### 6.2 AArch64

`getauxval(AT_HWCAP)` on Linux. The `-march=armv8-a+crypto` build flag is set by
the toolchain file; runtime gating still checks the HWCAP bits, so a binary built
with crypto support still runs on a CPU without it (falling back to portable code,
not trapping).

### 6.3 Neither platform

`aead_cpu_features()` returns 0, `aead_backend_best()` returns
`AEAD_BACKEND_SOFT`, and everything runs through the portable path. No `#error`, no
refusal to build.

### 6.4 Thread-safe initialisation

| Environment | Mechanism |
| --- | --- |
| C11 | `<stdatomic.h>`, CAS + release/acquire |
| GCC/Clang with `__atomic` | `__atomic_compare_exchange_n` |
| MSVC | `_InterlockedCompareExchange` |
| Strict C99, no atomics | requires `-DAEAD_SINGLE_THREADED_INIT`; `aead_cpu_init()` must be called before any thread is created |

The last case is stated in the header rather than papered over: a library that
silently assumes atomics on a platform without them is a data race waiting to
happen.

---

## 7. Tested CPU models (QEMU)

`scripts/qemu-matrix.sh` runs the test suite as a forced-backend x CPU-model
product. Eleven CPU models are exercised with the `soft` and `auto` backends:

| Arch | CPU | Features covered |
| --- | --- | --- |
| x86-64 | `qemu64` | baseline: no AES-NI, no PCLMUL, no AVX |
| x86-64 | `Nehalem` | PCLMUL, no AES-NI |
| x86-64 | `Westmere` | AES-NI + PCLMUL |
| x86-64 | `Haswell` | AVX2 + AES-NI + PCLMUL |
| x86-64 | `Skylake-Client` | AVX2 + AES-NI + PCLMUL |
| x86-64 | `Skylake-Server` | AVX-512 + VAES + VPCLMULQDQ |
| x86-64 | `max` | everything QEMU can emulate |
| AArch64 | `cortex-a53` | ARMv8-A, no crypto extension |
| AArch64 | `cortex-a72` | ARMv8-A + crypto extension |
| AArch64 | `cortex-a76` | ARMv8.2-A + crypto extension |
| AArch64 | `max` | everything QEMU can emulate |

**This is the evidence that no hardware instruction leaks into baseline code:** the
same binary runs on `qemu64` (no AES-NI at all) without SIGILL.

Note: QEMU 8.2's `-cpu max` reports `avx512f=0`, `vpclmulqdq=0`, `gfni=0` (CPUID
verified), so those families can only be proven by the **static** scan in
`scripts/qemu-verify-backend.sh`, not by execution under qemu-user.

---

## 8. Known portability limitations

1. **`CHAR_BIT != 8` targets are not supported.** The API is byte-oriented
   throughout.
2. **No macOS testing.** The design does not preclude it (no `long`, no pointer
   in a context, no unaligned-access assumption), but no claim is made.
   32-bit x86, ARMv7, RISC-V and MIPS64 **are** tested (see the matrix above).
   `loongarch64` and `ppc64le` toolchains exist but their cross compilers are
   not installed in the CI image, so they remain build-unverified.
   (AArch64 Clang is tested: the ARM CE kernels build and pass under clang 18,
   see the matrix above.)
3. **The `aead_cpu_info` struct is x86-specific.** On other platforms
   `aead_cpu_get_info()` returns `AEAD_ERR_NOT_SUPPORTED`. It is diagnostics only
   and never used for dispatch.
4. **s390x is tested by a dedicated gate but not performance-tuned.** It runs
   through the portable path; `scripts/build-s390x-endian.sh` builds the whole
   suite with `s390x-linux-gnu-gcc` and executes every binary under
   `qemu-s390x`, with an expected-outcome manifest (`tests/qemu-s390x.expect`)
   because some cases (OpenSSL comparisons, C++ link, SLH-DSA) cannot run
   there. Last run: 41 passed, 7 skipped, 0 failed.
5. **QEMU cannot execute AVX-512/VAES/GFNI code**, so those kernels are proven
   correct by static ISA scanning plus native testing, not by QEMU execution.
6. **MSVC C mode is `/std:c11`,** the closest available to C99. No C99-only
   construct that C11 removed is used, so this is a safe substitution; it is stated
   because it is a real difference in the command line.
7. **The C++ wrapper's `-fno-exceptions` support means `AEAD_CPP_THROW` is silently
   ignored** in such a translation unit, rather than becoming a compile error. That
   is deliberate: a build flag should not be able to break a header that is also
   used by a status-only caller.

---

## 9. 中文摘要

### 支持平台

x86-64 Linux（GCC/Clang）、x86-64 Windows（MSVC `/W4 /WX`）、AArch64 Linux
（交叉编译 + QEMU）、32 位 x86、ARMv7、RISC-V 64、MIPS64（均交叉 + QEMU）、
s390x 大端（构建并端序验证）。未测试：macOS 与其他大端目标；
loongarch64 / ppc64le 工具链已就绪但 CI 镜像未装交叉编译器。

### 语言要求

- **C：严格 C99**（`-std=c99`，`C_EXTENSIONS OFF`，无 GNU 扩展）。MSVC 用
  `/std:c11`，且**从不**加 `/permissive-`（那是 C++ 专用）。
- **C++：C++11 起**，验证到 C++20。28 种编译组合全部通过（4 标准 × 2 编译器 +
  no-exceptions + no-rtti + `AEAD_CPP_THROW`）。不要求 `std::string_view`。

### 端序保证

**所有上下文大小与所有输出字节在小端与大端主机上逐字节相同。** 由构造保证：

- 公共上下文只含 `uint8_t[N]` 与定宽标量（`uint32_t`、`uint64_t`）。无 `long`、
  无 `size_t`、无指针。
- 每个跨字节边界的多字节值都用显式辅助函数读写（`aead_load_be32` /
  `aead_load_be64`），**从不**用类型双关或 union。
- 每个已发布大小都有 `AEAD_STATIC_ASSERT` 编译期检查。

`tests/api/test_be_kat.c` 在大端主机上运行 KAT，`scripts/build-s390x-endian.sh`
在 QEMU s390x 上执行它——这是证据，而不只是设计论证。

**唯一用户可见的端序行为**：XTS 的数据单元索引按小端编码进 16 字节 tweak
（IEEE 1619 规定）。这是规范性质，不是主机性质。

### 对齐

**上下文要求 64 字节对齐**，且每个结构体自己声明了对齐（`AEAD_ALIGN(64)`），
所以直接声明结构体变量就自动正确。

**数据缓冲区（key、nonce、AAD、输入、输出、tag）不要求任何对齐**：每个后端对数
据使用非对齐加载。只有上下文需要对齐。

上下文**无指针**（不变式 I2），所以可以 `memcpy` 到新地址后继续使用，也可以按值
跨线程移动，C++ 移动构造函数因此实现为 `memcpy` 后清零源对象。

### 特性检测

- x86-64：CPUID + `XGETBV`。**AVX 与 AVX-512 的位包含操作系统支持检查**，否则
  指令会触发 #UD。
- AArch64：`getauxval(AT_HWCAP)`。运行时分派仍检查 HWCAP，所以带 crypto 编译的
  二进制仍能在无该扩展的 CPU 上运行（回退到便携路径，不崩溃）。
- 两者皆无：`aead_cpu_features()` 返回 0，一切走便携路径，不 `#error`。

### 已知限制

1. 不支持 `CHAR_BIT != 8`。
2. 未测试 macOS 与其他大端目标（s390x / MIPS64 已测）；
   loongarch64 / ppc64le 工具链存在但 CI 镜像未装编译器。
3. `aead_cpu_info` 是 x86 专用的诊断结构。
4. s390x 由专用门测试（`scripts/build-s390x-endian.sh`，59 项预期清单），
   走便携路径，未做性能调优；上次 41 通过 / 7 跳过 / 0 失败。
5. QEMU 无法执行 AVX-512/VAES/GFNI，这些内核靠静态 ISA 扫描 + 原生测试证明。
6. MSVC 的 C 模式是 `/std:c11`（最接近 C99 的可用选项）。
7. `-fno-exceptions` 翻译单元里 `AEAD_CPP_THROW` 被**静默忽略**（而不是编译错误），
   这样构建标志不会破坏只返回状态的调用方。

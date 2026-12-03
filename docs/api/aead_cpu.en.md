# `aead_cpu.h` — CPU detection, backend selection, test hooks

English | [简体中文](aead_cpu.zh.md)

---

## Dispatch rules (normative)

| # | Statement |
| --- | --- |
| D1 | Every backend is a compile-time-initialised read-only vtable. |
| D2 | A context latches a concrete backend at init; **never** `AEAD_BACKEND_AUTO`. |
| D3 | The hot path is one load from the context header plus one indexed load from a read-only table plus one indirect call. **No feature test, no atomics, no lock.** |
| D4 | Detection runs once per process and is published with a release-store / acquire-load pair. |
| D5 | Changing the preference affects only contexts created **afterwards**. |
| D6 | **There is no silent fallback**: forcing an unusable backend is an error. |
| D7 | Every backend must pass the same KAT and parity suite as SOFT. |
| D8 | Tests can prove a backend's **kernel** ran: per-kernel counters, a poison backend, and a disassembly audit of the soft object. |
| D9 | No ifunc, no constructor-order dependence, no dlopen probing. |
| D10 | The environment is **never** read in a default build; an attacker-settable env var that downgrades crypto is a vulnerability, not a feature. |

---

## CPU feature bits

| Value | Name | Meaning |
| --- | --- | --- |
| `0x00000001` | `AEAD_CPU_AESNI` | x86 AES-NI |
| `0x00000002` | `AEAD_CPU_PCLMUL` | x86 PCLMULQDQ |
| `0x00000004` | `AEAD_CPU_SSSE3` | x86 SSSE3 |
| `0x00000008` | `AEAD_CPU_SSE41` | x86 SSE4.1 |
| `0x00000010` | `AEAD_CPU_AVX` | x86 AVX + OSXSAVE + XCR0.YMM |
| `0x00000020` | `AEAD_CPU_AVX2` | x86 AVX2 (implies AVX usable) |
| `0x00000040` | `AEAD_CPU_VAES` | x86 VAES |
| `0x00000080` | `AEAD_CPU_VPCLMUL` | x86 VPCLMULQDQ |
| `0x00000100` | `AEAD_CPU_GFNI` | x86 GFNI |
| `0x00000200` | `AEAD_CPU_AVX512F` | x86 AVX-512F + XCR0 opmask/ZMM |
| `0x00000400` | `AEAD_CPU_AVX512VL` | x86 AVX-512VL |
| `0x00000800` | `AEAD_CPU_AVX512BW` | x86 AVX-512BW |
| `0x00001000` | `AEAD_CPU_SHA` | x86 SHA-NI |
| `0x00002000` | `AEAD_CPU_NEON` | AArch64 Advanced SIMD |
| `0x00004000` | `AEAD_CPU_ARM_AES` | AArch64 FEAT_AES |
| `0x00008000` | `AEAD_CPU_ARM_PMULL` | AArch64 FEAT_PMULL |
| `0x00010000` | `AEAD_CPU_ARM_SHA2` | AArch64 FEAT_SHA256 |

---

## `aead_cpu_init`

```c
aead_status aead_cpu_init(void);
```

| Item | Description |
| --- | --- |
| Parameters | none |
| Returns | `AEAD_OK` |
| Errors | `AEAD_ERR_INTERNAL` (initialisation failure on the rare strict-C99 platform without atomics) |
| Thread safety | yes. Idempotent |
| Constant time | not applicable |

On C11 and on compilers with `__atomic` builtins or MSVC interlocked intrinsics
this is lock-free (CAS + release/acquire). On a strict C99 compiler with no
atomics the build requires `AEAD_SINGLE_THREADED_INIT` and `aead_cpu_init()`
must be called before any thread is created; the header says so rather than
pretending otherwise.

---

## `aead_cpu_features`

```c
uint32_t aead_cpu_features(void);
```

| Item | Description |
| --- | --- |
| Returns | raw feature bits; **immutable after the first init** |
| Errors | none |
| Thread safety | yes |
| Constant time | yes |

## `aead_cpu_has`

```c
int aead_cpu_has(uint32_t mask);
```

| Item | Description |
| --- | --- |
| Parameters | `mask` — feature bit mask |
| Returns | non-zero when every bit in `mask` is present. **`mask == 0` returns 1** |
| Errors | none |
| Thread safety | yes |
| Constant time | yes |

---

## Backend queries

### `aead_backend_best`

```c
aead_backend aead_backend_best(void);
```

| Item | Description |
| --- | --- |
| Returns | best backend for this CPU. **Never returns `AEAD_BACKEND_AUTO`** |
| Errors | none |
| Thread safety | yes |
| Constant time | yes |

### `aead_backend_available`

```c
int aead_backend_available(aead_backend backend);
```

| Item | Description |
| --- | --- |
| Returns | 1 when this CPU can run the backend (`AEAD_BACKEND_SOFT` always returns 1) |
| Errors | none |
| Thread safety | yes |
| Constant time | yes |

### `aead_backend_compiled`

```c
int aead_backend_compiled(aead_backend backend);
```

| Item | Description |
| --- | --- |
| Returns | 1 when this build contains the code for the backend |
| Errors | none |
| Thread safety | yes |
| Constant time | yes |

**`available` and `compiled` are different questions**: a backend can be
compiled in but unrunnable on this CPU (VAES code on Nehalem), or supported by
this CPU but not compiled in (`-DAEAD_ARCH_X86_64=OFF`). Both must be true to
use it.

### `aead_backend_name`

```c
const char *aead_backend_name(aead_backend backend);
```

| Item | Description |
| --- | --- |
| Returns | **Never NULL**: `"auto"`, `"soft"`, `"aesni"`, `"avx2"`, `"vaes"`, `"avx512"`, `"gfni"`, `"neon"`, `"unknown"` |
| Errors | none |
| Thread safety | yes. Static storage |
| Constant time | not applicable |

### `aead_backend_from_name`

```c
aead_status aead_backend_from_name(const char *name, aead_backend *out);
```

| Item | Description |
| --- | --- |
| Parameters | `name` — a spelling from `aead_backend_name()`, case-insensitive; `out` — output |
| Returns | `AEAD_OK` |
| Errors | `AEAD_ERR_NULL_PTR`, `AEAD_ERR_NOT_SUPPORTED` (unrecognised). On failure `*out` is untouched |
| Thread safety | yes |
| Constant time | no (name lookup) |

---

## Global forcing

### `aead_backend_force`

```c
aead_status aead_backend_force(aead_backend backend);
```

| Item | Description |
| --- | --- |
| Parameters | `backend` — `AEAD_BACKEND_AUTO` clears the override; `AEAD_BACKEND_SOFT` is always allowed; anything else only when compiled in AND available |
| Returns | `AEAD_OK` |
| Errors | `AEAD_ERR_BACKEND_UNAVAILABLE` (**never a silent fallback**), `AEAD_ERR_INVALID_ARG` (out-of-range id) |
| Thread safety | yes. One atomic word, read once at context init. A context created concurrently with a change observes either the old or the new value; both are valid and neither is torn |
| Constant time | yes |

### `aead_backend_forced`

```c
aead_backend aead_backend_forced(void);
```

| Item | Description |
| --- | --- |
| Returns | the backend currently forced, or `AEAD_BACKEND_AUTO` |
| Errors | none |
| Thread safety | yes |
| Constant time | yes |

---

## Test hooks

Test hooks are **opt-in**. Define `AEAD_ENABLE_TEST_HOOKS` before including this
header to get them; the default build contains none of this code, so the poison
backend and the counter table cannot reach a shipped binary by accident.

**A negative switch was deliberately rejected** (`AEAD_NO_TEST_HOOKS`): a
forgotten `-DAEAD_NO_TEST_HOOKS` leaves the poison backend and the counter table
in production, adding both attack surface and size, and the mistake fails
silently. A forgotten opt-in fails loudly at link time instead.

### `aead_backend_use_counts`

```c
const uint64_t *aead_backend_use_counts(void);
```

| Item | Description |
| --- | --- |
| Returns | array of **per-kernel-invocation** counters indexed by `aead_backend` (`AEAD_BACKEND_COUNT` entries). Library-owned, read-only to the caller, never freed |
| Errors | none |
| Thread safety | yes (reads may tear, but it is a test observation channel only) |
| Constant time | yes |

**This function is declared in every build** (API-freeze amendment A1). The
definition in `src/core/aead_backend_hooks.c` is unconditional, so the symbol
is present in every build. In a build without `AEAD_ENABLE_TEST_HOOKS` no
instrumentation is compiled in, so every entry stays zero -- which is correct
rather than a defect: the counters are a test observation channel, and keeping
them live in production would cost an atomic RMW on every block call purely for
a question only tests ask.

Counters are incremented **inside each kernel body**, not at context creation,
so a dispatcher that latches VAES and calls the portable kernel does **not**
increment the VAES entry.

### `aead_backend_force_poison` (`AEAD_ENABLE_TEST_HOOKS` only)

```c
#define AEAD_BACKEND_POISON 0xFFu
aead_status aead_backend_force_poison(void);
```

The poison backend: a backend id outside the normal range whose every kernel
increments its counter and returns `AEAD_ERR_INTERNAL`. A test that forces it
must observe `AEAD_ERR_INTERNAL` on the first call, which proves the dispatch
path is live and not bypassed.

`AEAD_BACKEND_POISON` is only defined when the hooks are enabled, so code that
mentions it **does not compile** in a default build.

---

## `aead_backend_selftest`

```c
aead_status aead_backend_selftest(aead_backend backend);
```

| Item | Description |
| --- | --- |
| Parameters | `backend` — backend to test |
| Returns | `AEAD_OK` when every vector matches |
| Errors | `AEAD_ERR_INTERNAL` (mismatch: broken CPU or miscompiled backend), `AEAD_ERR_INVALID_ARG` (`AEAD_BACKEND_AUTO`, or an id outside the enum: there is nothing to test), `AEAD_ERR_BACKEND_UNAVAILABLE` (CPU cannot run it), `AEAD_ERR_NOT_SUPPORTED` (not compiled in) |
| Thread safety | yes |
| Constant time | not applicable |

This is the only mechanism that lets a **field deployment** prove at startup
that the accelerated path executes correctly, which is the exact failure mode a
microcode or hypervisor bug produces.

---

## CPU information (diagnostics only; never used for dispatch)

```c
typedef struct aead_cpu_info {
    char     vendor[13];
    char     brand[49];
    uint32_t family;
    uint32_t model;
    uint32_t stepping;
    uint32_t feature_bits;      /* the USABLE bits, after the XGETBV check */
    uint32_t reserved;
} aead_cpu_info;
```

### `aead_cpu_get_info`

```c
aead_status aead_cpu_get_info(aead_cpu_info *out);
```

| Item | Description |
| --- | --- |
| Parameters | `out` — output |
| Returns | `AEAD_OK` |
| Errors | `AEAD_ERR_NULL_PTR`, `AEAD_ERR_NOT_SUPPORTED` (no CPUID on non-x86) |
| Thread safety | yes |
| Constant time | not applicable |

---

## See also

- [guide/backends.en.md](../guide/backends.en.md) — the fallback ladder and forcing a backend in practice
- [`aead_common.h`](aead_common.en.md) — the `aead_backend` enum

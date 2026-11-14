# Backends and CPU features

English | [简体中文](backends.zh.md)

---

## The fallback ladder

On x86-64 the library has six backends, on AArch64 one, plus one portable backend
that is always available. Every backend is a **compile-time-initialised read-only
vtable**; a context latches a concrete backend id at init.

| Backend | Platform | Required CPU features | Notes |
| --- | --- | --- | --- |
| `AEAD_BACKEND_SOFT` | all | none | portable C99, **always available** |
| `AEAD_BACKEND_AESNI` | x86-64 | AES-NI + PCLMUL + SSE4.1 | |
| `AEAD_BACKEND_AVX2` | x86-64 | + AVX2 | |
| `AEAD_BACKEND_VAES` | x86-64 | + VAES + VPCLMULQDQ | |
| `AEAD_BACKEND_AVX512` | x86-64 | + AVX-512F/VL/BW | |
| `AEAD_BACKEND_GFNI` | x86-64 | + GFNI | fastest path for SM4 and GHASH |
| `AEAD_BACKEND_NEON` | AArch64 | crypto extensions + NEON | |

**Note**: `AEAD_BACKEND_AUTO` (value 0) is a **request value only**. A context
**always** latches a concrete backend; `aead_key_backend()` never returns `AUTO`.

---

## Dispatch rules (normative)

| # | Statement |
| --- | --- |
| D1 | Every backend is a compile-time-initialised read-only vtable. |
| D2 | A context latches a concrete backend at init. |
| D3 | Hot path = one header load + one indexed load + one indirect call. No feature test, no atomics, no lock. |
| D4 | Detection runs once per process, published with a release-store / acquire-load pair. |
| D5 | Changing the preference affects only contexts created afterwards. |
| D6 | **There is no silent fallback**: forcing an unusable backend is an error. |
| D7 | Every backend must pass the same KAT and parity suite as SOFT. |
| D8 | Tests can prove a backend's kernel ran (per-kernel counters, a poison backend, disassembly audit). |
| D9 | No ifunc, no constructor-order dependence, no dlopen probing. |
| D10 | The default build **never** reads the environment. |

**D6 is the most important one**: if you force `AEAD_BACKEND_VAES` and the CPU
does not support it, you get `AEAD_ERR_BACKEND_UNAVAILABLE`, not "silently fall
back to soft and carry on". A silent fallback would silently invalidate a
security assumption ("I am on the constant-time path").

---

## CPU feature table

| Bit | Macro | Meaning |
| --- | --- | --- |
| `0x00000001` | `AEAD_CPU_AESNI` | x86 AES-NI |
| `0x00000002` | `AEAD_CPU_PCLMUL` | x86 PCLMULQDQ |
| `0x00000004` | `AEAD_CPU_SSSE3` | x86 SSSE3 |
| `0x00000008` | `AEAD_CPU_SSE41` | x86 SSE4.1 |
| `0x00000010` | `AEAD_CPU_AVX` | x86 AVX + OSXSAVE + XCR0.YMM |
| `0x00000020` | `AEAD_CPU_AVX2` | x86 AVX2 |
| `0x00000040` | `AEAD_CPU_VAES` | x86 VAES |
| `0x00000080` | `AEAD_CPU_VPCLMUL` | x86 VPCLMULQDQ |
| `0x00000100` | `AEAD_CPU_GFNI` | x86 GFNI |
| `0x00000200` | `AEAD_CPU_AVX512F` | x86 AVX-512F |
| `0x00000400` | `AEAD_CPU_AVX512VL` | x86 AVX-512VL |
| `0x00000800` | `AEAD_CPU_AVX512BW` | x86 AVX-512BW |
| `0x00001000` | `AEAD_CPU_SHA` | x86 SHA-NI |
| `0x00002000` | `AEAD_CPU_NEON` | AArch64 Advanced SIMD |
| `0x00004000` | `AEAD_CPU_ARM_AES` | AArch64 FEAT_AES |
| `0x00008000` | `AEAD_CPU_ARM_PMULL` | AArch64 FEAT_PMULL |
| `0x00010000` | `AEAD_CPU_ARM_SHA2` | AArch64 FEAT_SHA256 |

**The AVX and AVX-512 bits include the OS-support check**: a CPUID bit alone is
not enough, `XGETBV` must also confirm the OS saves YMM/ZMM state. Otherwise an
AVX instruction raises #UD. The header states this, because omitting it crashes
under some hypervisors.

---

## Introspection

```c
#include <aead/aead.h>

printf("features: 0x%08x\n", (unsigned)aead_cpu_features());

printf("best: %s\n", aead_backend_name(aead_backend_best()));

if (aead_cpu_has(AEAD_CPU_AESNI)) { /* AES-NI available */ }
if (aead_cpu_has(AEAD_CPU_GFNI))  { /* GFNI available (fastest SM4 path) */ }

/* Combined check: every bit must be present */
if (aead_cpu_has(AEAD_CPU_AVX512F | AEAD_CPU_AVX512VL | AEAD_CPU_AVX512BW)) {
    /* AVX-512 fully available */
}

/* mask == 0 returns 1 (contract) */
assert(aead_cpu_has(0) == 1);
```

Compilable example: `docs/snippets/snippet_backends.c`.

### CPU information

```c
aead_cpu_info info;
if (aead_cpu_get_info(&info) == AEAD_OK) {
    printf("%s (%s) family %u model %u stepping %u\n",
           info.vendor, info.brand,
           (unsigned)info.family, (unsigned)info.model, (unsigned)info.stepping);
}
```

**Diagnostics only, never used for dispatch.** Dispatch looks only at
`aead_cpu_features()`.

---

## `available` and `compiled` are two different questions

```c
if (aead_backend_available(AEAD_BACKEND_VAES) &&
    aead_backend_compiled(AEAD_BACKEND_VAES)) {
    /* compiled in AND this CPU can run it */
}
```

| Case | `available` | `compiled` |
| --- | --- | --- |
| VAES code on Nehalem | 0 | 1 |
| `-DAEAD_ARCH_X86_64=OFF` but the CPU supports AVX2 | 1 | 0 |
| SOFT | 1 | 1 |

**Both must be true to use it.**

---

## Forcing a backend

```c
/* Force the portable backend (deterministic builds, constant-time verification) */
aead_status st = aead_backend_force(AEAD_BACKEND_SOFT);
if (st != AEAD_OK) {
    /* Should not happen: SOFT is always allowed */
}

/* Every context created afterwards uses SOFT */
aead_key k;
aead_key_init(&k, AEAD_CIPHER_AES_128, key_bytes, 16);
assert(aead_key_backend(&k) == AEAD_BACKEND_SOFT);

/* Clear the override */
aead_backend_force(AEAD_BACKEND_AUTO);
```

### Forcing an unavailable backend

```c
st = aead_backend_force(AEAD_BACKEND_AVX512);
if (st == AEAD_ERR_BACKEND_UNAVAILABLE) {
    /* CPU does not support it, or it is not compiled in. No silent fallback. */
}
```

**This is D6 in action.** A silent fallback would silently invalidate the
assumption "I am on the AVX-512 path", which may be a security or performance
assumption that matters.

### Thread semantics

`aead_backend_force` is **one atomic word**, read once at context init.

- A context created **concurrently** with a change observes either the old or the
  new value; both are valid and neither is torn.
- Existing contexts are **unaffected** (D5).

---

## Per-context backend instead of global forcing

Better than global forcing is to specify the backend directly in
`aead_key_init_ex()`:

```c
aead_key k;
aead_status st = aead_key_init_ex(&k, AEAD_CIPHER_AES_256, key_bytes, 32,
                                  AEAD_BACKEND_VAES);
if (st == AEAD_ERR_BACKEND_UNAVAILABLE) {
    /* Fall back to your own choice, rather than letting the library decide */
}
```

This way each context is independent and unaffected by other threads' global
state.

---

## Self-test

```c
/* Optional: run the KATs of every compiled backend at startup */
if (aead_selftest_all() != AEAD_OK) {
    /* A backend KAT failed: broken CPU or miscompiled backend */
}

/* Or test one */
if (aead_backend_selftest(AEAD_BACKEND_GFNI) != AEAD_OK) {
    /* ... */
}
```

**Why this matters**: a microcode update or hypervisor bug can produce a CPU where
"the instruction exists but the result is wrong". The KAT is the only mechanism
that lets a field deployment prove at startup that the accelerated path executes
correctly.

---

## Test hooks (`AEAD_ENABLE_TEST_HOOKS` only)

```c
/* build with -DAEAD_ENABLE_TEST_HOOKS */
const uint64_t *counts = aead_backend_use_counts();
printf("vaes kernel invocations: %llu\n",
       (unsigned long long)counts[AEAD_BACKEND_VAES]);
```

Counters are incremented **inside each kernel body**, not at context creation, so
a dispatcher that latches VAES and calls the portable kernel does **not**
increment the VAES entry.

**In a default build**: the declaration of `aead_backend_use_counts()` exists
(API-freeze amendment A1), but there is no instrumentation, so every entry stays
zero. That is correct rather than a defect: the counters are a test observation
channel, and keeping them live in production would cost an atomic RMW on every
block call.

`AEAD_BACKEND_POISON` is defined only when the hooks are enabled, so code that
mentions it **does not compile** in a default build -- deliberately.

---

## Performance ladder (measured)

Reference machine (AMD Ryzen 9 7945HX, WSL2, 64 KiB, TSC cpb):

| Operation | soft | aesni | avx2 | vaes | avx512 | gfni |
| --- | --- | --- | --- | --- | --- | --- |
| AES-CTR | 2700 | 0.24 | 0.38 | 0.34 | **0.14** | 0.14 |
| SM4-CTR | 24.1 | 22.8 | 22.7 | 22.5 | 23.3 | **3.49** |
| GHASH (kernel) | 332 | 0.46 | 0.45 | 0.50 | **0.25** | 0.25 |

**Note**: these are **kernel** numbers from `bench_x86`. The public one-shot
`aead_ghash()` does not go through the dispatch table and measures about 326 cpb;
AES-GCM is affected by the same gap and measures about 319 cpb. See the "known
gaps" section of [performance.md](../performance.md).

---

## Choosing a backend

| Requirement | Recommendation |
| --- | --- |
| maximum performance | do nothing; let `AUTO` pick the best |
| deterministic builds (reproducible) | `aead_backend_force(AEAD_BACKEND_SOFT)` |
| constant-time SM4 | confirm `aead_key_backend()` is `GFNI` or `NEON`; otherwise force and check the error code |
| prove correctness at startup | `aead_selftest_all()` |
| per-context control | `aead_key_init_ex()`, not global forcing |

---

## See also

- [`aead_cpu.h`](../api/aead_cpu.en.md) — full reference for every function
- [security.en.md](security.en.md) — constant-time guarantees
- [performance.md](../performance.md) — full performance data
- `docs/snippets/snippet_backends.c` — compilable example

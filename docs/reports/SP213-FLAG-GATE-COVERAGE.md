# SP213 — the compile-flag gate could not see the flags it was installed to protect

**Date:** 2026-11-08
**Host:** AMD Ryzen 9 7945HX (Zen 4); gcc 13.3.0, clang 18.1.3, and the
aarch64 / armv7 / riscv64 / mips64 / s390x / ppc64le cross compilers are
installed (`cmake/toolchain-*.cmake`).
**Scope:** `scripts/verify-isa-flags.sh` (CTest `isa_compile_flags`), plus the
SP212 record correction. No product code changed.
**Status:** closed after one independent review round (findings #1..#3 fixed,
#4..#6 corrected in the record; see §7).

## 1. Defect

The gate exists to prove that the per-file options in `CMakeLists.txt` reach the
object files ("without it a kernel can be compiled without its ISA flag and
silently fall back to scalar code while every test still passes",
`tests/CMakeLists.txt:440`). Three defects made it unable to do that:

1. **The extractor only understood `-m*`.** `flags_for()` ran
   `re.findall(r'(-m[a-z0-9][a-z0-9.]*)', line)`, so no non-`-m` option was
   ever reported, let alone asserted. Every `-f` option in the build was
   invisible.
2. **Most per-file branches had no assertion at all.** `DUMMIES` covered 7 of
   the 15 x86 filename branches and 2 ARM ones; `arm_digest_cpu.c` — the file
   whose silent stub was D-283 — had no dummy at all, the wide-kernel OR-list
   had one dummy for three filename shapes, and the five foreign architectures
   in `src/sp4/` were not covered by anything.
3. **The gate failed OPEN.** The extraction result was consumed through process
   substitution, whose exit status is invisible, so a broken pattern or a
   configure that produced no rules left the loop with no input and the script
   printed `RESULT: PASS` with **zero assertions**.

Consequences already in the tree at the time of this report (all measured,
`build/SP210-*.md`, `build/SP212-BMI-SHA3.md`):

| option | file | measured value | gate coverage before |
|---|---|---|---|
| `-funroll-loops` | `sha3_bmi.c` | −4.2…−9.0% on SHA3/SHAKE at 64 KiB (SP212 A/B) | none |
| `-fschedule-insns` (GNU) | `sha512_avx2.c` | −1.7…−3.5% on the SHA-512 family (SP210 A/B) | none |
| `-mavx2 -mavx512f -mavx512vl` | `pq_keccak_avx512vl.c` | 1.85x kernel (SP205) | none |
| `-march=armv8.2-a+sha3` | `sha512_ce.c` | required to compile FEAT_SHA512 at all | only "some -march" |
| `-mfpu=crypto-neon-fp-armv8` | ARM32 `*_ce.c` / `ghash_pmull.c` / `arm_digest_cpu.c` | required for AESE/AESMC/VMULL.P64 and for the HWCAP query itself (D-283) | not covered (aarch64-only gate) |
| `-mgfni … -msse4.1` | `sm4_gfni512.c` | 6.57x SM4-CTR (plan R12) | none |

Probe on the real build (`ninja -t commands`, `.opencode/tmp/sp213_probe_extract.py`):

```
pq_keccak_avx512vl.c  old extractor saw: '-mavx2 -mavx512f -mavx512vl'  (and no dummy existed)
sha3_bmi.c            old extractor saw: '-mbmi'                        (-funroll-loops lost)
sha512_avx2.c         old extractor saw: '-mavx2 -maes -mpclmul -mbmi -mbmi2'  (-fschedule-insns lost)
```

**Why the performance gate cannot stand in for this.** The perf gate passes on
`cpb <= 1.2 x floor`. Dropping `-funroll-loops` costs 4.8–7.0% and dropping
`-fschedule-insns` costs 1.7–3.5%, against floors that sit 14% (sha-512) and
6.2/9.6% (sha3) away from the measurement. Every one of those regressions is
inside the PASS band, so a compile-flag assertion is the only guard that fires.

## 2. Fix

`scripts/verify-isa-flags.sh`:

- `flags_for()` computes each dummy's per-file options **by subtraction**: a
  `plain_baseline.c` dummy per source directory matches no branch, so its
  option list is the baseline; every other dummy reports the tokens it has on
  top of it, in CMake's order, including `-f` flags. `-I/-D/-o/-M*` tokens are
  plumbing and are dropped.
- **Fail closed**: the extraction output is captured (`out=$(flags_for …)`), and
  a non-zero status or empty output is a counted FAIL. Empty input can no
  longer produce `RESULT: PASS`.
- Dummies for every x86 filename branch, including one per shape of the
  wide-kernel OR-list (`gcm_avx512.c`, `xts_vaes512.c`, `ghash_vpclmul.c`), and
  for `ghash_pmull.c` / `arm_digest_cpu.c` on the ARM side.
- Six cross sections, each asserting the per-file options of its architecture:
  aarch64 (values of `-march=`), arm32 (the crypto-FPU selection),
  riscv64, mips64, loongarch64, s390x, ppc64le. Configure-only — the options
  live in `build.ninja`, no object is needed.
- Compiler-dependent branches are read from the throw-away configure, never
  assumed: `-fno-inline-functions` on the wide GHASH/GCM kernels (Clang),
  `-fschedule-insns` on `sha512_avx2.c` (GNU), and `-mlsx` vs
  `-march=loongarch64 -Wa,-mlsx` for the LoongArch LSX kernel.
- A **compiled** dummy with no `case` is a failure, as is an unknown
  `arch:file` pair; a missing cross compiler is a loud `SKIP` counted in the
  RESULT line.

Result: 43 assertions across 8 configure targets.

## 3. Red proof — the old gate is blind, the new one is not

### R1 `.opencode/tmp/sp213_mut.sh` — three compile-clean, runtime-silent mutations

1. `sha3_bmi.c`: `-mbmi -funroll-loops` → `-mbmi`
2. `sha512_avx2.c`: remove the GNU `-fschedule-insns`
3. `sha512_ce.c`: `-march=armv8.2-a+sha3` → `-march=armv8.2-a+sha3+sm4`

```
orig CMakeLists sha256   34155e86f3ba62e9a653287380716e9be43180d436c3a41feb3a68e8c35b5e2c
mutated sha256           855a551d483ee96c14f363faa25e6989424e31147a7f301eb5ae12301d88228f
== OLD gate on the mutated tree
old gate rc=0   RESULT: PASS
== NEW gate on the mutated tree
new gate rc=1
  FAIL  sha3_bmi.c             expected "-mbmi -funroll-loops", got "-mbmi"
  FAIL  sha512_avx2.c          expected "-mavx2 -maes -mpclmul -mbmi -mbmi2 -fschedule-insns", got "-mavx2 -maes -mpclmul -mbmi -mbmi2"
  FAIL  sha512_ce.c            expected "-march=armv8.2-a+sha3", got "-march=armv8.2-a+sha3+sm4"
RESULT: FAIL (3 problem(s), 0 skipped)
RED PROOF OK
restored CMakeLists 34155e86… / gate 929c529f…
```

### R2/R3 `.opencode/tmp/sp213_red2.sh` — the gate must fail closed

```
== failopen: rc=1
  FAIL  per-file option extraction failed for the x86 tree (rc=1)
RESULT: FAIL (1 problem(s), 0 skipped)
R2 OK: extraction failure reported (fail-closed)
== nocase: rc=1
  FAIL  foo_shani.c has no expectation; add a case for it
RESULT: FAIL (1 problem(s), 0 skipped)
R3 OK: unasserted dummy reported
real gate untouched (929c529f…)
```

R2 is the audit finding #1 regression test: with the old wiring the same
mutation produced `RESULT: PASS`.

## 4. Green proof

```
bash scripts/verify-isa-flags.sh --work build/verify-isa-flags-sp213
  per-file option expectations for compiler id: GNU
  x86-64 15 OK / aarch64 7 OK / arm32 7 OK / riscv64 2 OK /
  mips64 1 OK / loongarch64 2 OK / s390x 2 OK / ppc64le 1 OK
RESULT: PASS                       (76 s standalone, build/sp213-gate.log)

CC=clang CXX=clang++ bash scripts/verify-isa-flags.sh --work build/verify-isa-flags-sp213-clang
  per-file option expectations for compiler id: Clang
  OK  gcm_avx512.c  … -mpclmul -fno-inline-functions
  OK  sha512_avx2.c -mavx2 -maes -mpclmul -mbmi -mbmi2        (no -fschedule-insns)
RESULT: PASS                       (build/sp213-gate-clang.log)

ctest -j16  build-deliver        121/121 passed, 0 failed   (isa_compile_flags 82.6 s)
ctest -j16  build-deliver-asio   120/120 passed, 0 failed   (isa_compile_flags 81.1 s)
```

C0: no product source or `CMakeLists.txt` change survives
(`CMakeLists.txt` 34155e86…, `src/x86/sha3_bmi.c` d682f7dd…), and
`cmake --build build-deliver` reports "ninja: no work to do".

## 5. The SP212 record

`build/SP212-BMI-SHA3.md` claimed "the gate numbers did not change because
`sha3_bmi.c` was never part of the gate's reported primitives". Corrected in
place: `sha3_bmi.c` is the permutation behind the gate's `sha3-256`/`sha3-512`
rows (`src/soft/digest_api.c:1862`), and the numbers did move
(4.329294→4.124163 and 7.935553→7.557475 against `baseline.tsv`). The floors
are design points, so they now sit 6.20%/9.56% **above** the measured rows (the
rows are 5.84%/8.73% below the floors; regressions up to those percentages are
still reported as PASS). `assert-floor-headroom.py` declares exactly that range
and reports `RESULT: PASS`.

## 6. Limits (verified, not assumed)

- **ppc64le per-file branch is unobservable from flags.** The toolchain already
  puts `-mcpu=power8 -maltivec -mvsx` on every source, so the branch adds no
  token; removing it changes nothing measurable here. The section asserts
  `(none)` so a *new* option would still be caught.
- The six extra architectures are **configure-only**: they prove the options
  reach `build.ninja`, not that the object compiles or runs. The existing cross
  builds and qemu runs cover execution.
- **MSVC is not covered** by this gate: `cmake/msvc_arch_props.cmake` has no
  `_bmi` mapping and MSVC has no `-funroll-loops` equivalent, so the SP212 flag
  and `-fschedule-insns` are GCC/Clang-only by construction.
- ARM wall-clock speedups remain unmeasured (no ARM hardware, D-393); this
  gate is a compile-flag assertion, not a performance measurement.
- The gate is native-only and re-enters CMake, so it must not run inside the
  same build's configure (unchanged from SP169).

## 7. Review round

An independent read-only review reproduced R1/R2/R3 and the green runs, and
found: **(#1, medium)** the gate failed open on extraction errors — fixed
(`out=$(flags_for …)`, non-zero/empty ⇒ FAIL) with R2 as its regression test;
**(#2, low-medium)** the guard only covered compiled-but-unasserted dummies —
fixed by adding the missing dummies (`xts_vaes512.c`, `ghash_vpclmul.c`,
`ghash_pmull.c`, `arm_digest_cpu.c`) and the ARM32 section that makes the last
two observable; **(#3, low)** the non-x86/ARM branches were uncovered and
undeclared — fixed by the six cross sections; **(#4/#5)** the report had the
floor direction inverted and one coverage note wrong — corrected; **(#6)**
runtime 76–83 s, not 40–42 s. The review's own Clang concern (expectations
written but never exercised) is closed by the `CC=clang` run above.

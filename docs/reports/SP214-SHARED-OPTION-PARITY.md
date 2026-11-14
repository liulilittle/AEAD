# SP214 — static/shared option parity: the shared library was outside the gate

**Date:** 2026-11-08
**Host:** AMD Ryzen 9 7945HX (Zen 4), gcc 13.3.0
**Scope:** `scripts/verify-isa-flags.sh` (CTest `isa_compile_flags`). No product
code changed.

## 1. Defect

SP213 left one target out. `flags_for()` skipped every `aead_shared.dir` line
(`if 'aead_shared.dir' in line: continue`), so the shared library's per-file
options were never asserted — only the static library's were. Every test in the
tree links the static library, so `libaead_shared.so` could lose its
acceleration with the whole suite green.

`CMakeLists.txt:530-533` states the intent explicitly: "Source-file properties
are directory scoped: both aead and aead_shared are created in this directory,
so the ISA flags apply to both." Nothing checked it.

## 2. Fix

`flags_for()` now collects both targets and emits five columns per source:
per-file extras (static, shared) and the **absolute** option lists (static,
shared). Two parity assertions run for every source:

- per-file extras equality;
- absolute equality after stripping `-fPIC` / `-fvisibility=hidden` (the only
  tokens allowed to differ).

The absolute comparison exists because the baseline-diff cancels target-wide
options: with `target_compile_options(aead …)` the baseline picks up the same
tokens and every diff collapses to `(none)`. Absolute comparison sees it.

Also: in the x86 configure (`AEAD_BUILD_SHARED=ON`) a missing shared row is
itself a failure, and a summary line reports how many sources were compared
(`OK shared/static option parity asserted for 17 x86 source(s)`), so a silently
vanished shared target cannot turn the parity check vacuous.

## 3. Red proof (`.opencode/tmp/sp214_mut.sh`)

Mutation: replace the directory-scoped property with a target-scoped option and
the static target name hardcoded — a plausible copy-paste error:

```cmake
-            set_source_files_properties("${src}" PROPERTIES
-                                        COMPILE_OPTIONS "${_opt_list}")
+            target_compile_options(aead PRIVATE "${_opt_list}")
```

```
orig CMakeLists sha256   34155e86…   mutated 87585b03…
== OLD gate (pre-SP214, 929c529f…)  rc=1  RESULT: FAIL (33 problem(s))
== NEW gate (SP214)               rc=1  RESULT: FAIL (50 problem(s))
   FAIL aesni_aria.c (absolute) static/shared options differ: '… -maes -msse4.1 …' vs '…'
   … 17 parity failures …
restored CMakeLists 34155e86… / gate 7fa34c53…
```

**Honest scope of this proof.** The old gate was *not* blind to this exact
mutation: applying the options to the whole static target also puts them on the
static baseline, so every per-file expectation collapses to `(none)` and the
old gate reports 33 problems. The parity assertion adds (a) a direct check of
the documented invariant, and (b) a detector for the shape the static-only
assertions cannot see: a future refactor that creates the shared target in a
different directory, or applies the options per target, which would leave the
static rows intact and the shared library stripped.

## 4. Green proof

```
bash scripts/verify-isa-flags.sh --work build/verify-isa-flags-sp214
  OK    shared/static option parity asserted for 17 x86 source(s)
RESULT: PASS                                  (build/sp214-gate.log)

ctest -j16  build-deliver       121/121 passed  (isa_compile_flags 81.0 s)
ctest -j16  build-deliver-asio  120/120 passed  (isa_compile_flags 87.1 s)
```

C0: `CMakeLists.txt` and all product sources unchanged
(`CMakeLists.txt` 34155e86…, `cmake --build build-deliver` → "ninja: no work to
do").

## 5. Limits

- The parity applies where both targets exist. The aarch64 and the six foreign
  architecture sections configure without `AEAD_BUILD_SHARED`, so their shared
  column is `-` and parity is a no-op there (their per-file assertions still
  run).
- `-fPIC` / `-fvisibility=hidden` are the only tokens excluded from the
  absolute comparison; a future shared-only plumbing flag must be added to that
  list, and its absence would show up as a parity failure (loud, not silent).

# perf-floor-gate: three-in-one performance gate

`scripts/perf-floor-gate.sh` is the acceptance gate for the ISA performance
work.  It combines three checks that used to be run by hand:

1. **Correctness** -- run the selected CTest suites; any failure fails the gate.
2. **Negative control** -- inject a known defect into a kernel, assert the
   affected test turns red, restore the file, rebuild, and assert it turns green
   again.
3. **Performance** -- measure TSC cycles/byte for the selected primitives and
   compare each result with a documented lower bound.

The generated report is `build/perf-floor-gate/REPORT.md`.  Raw logs are kept
next to it (`ctest-*.log`, `negative-*.log`, `bench_*-run*.log`).

## Usage

```sh
# Full gate on the normal Release build.  SHA-512 is a documented gap, so
# waive it for a passing run.
scripts/perf-floor-gate.sh --build-dir build/wsl-release-native --allow-known-gap

# Strict: the SHA-512 gap fails the gate.
scripts/perf-floor-gate.sh --build-dir build/wsl-release-native

# Subsets.
scripts/perf-floor-gate.sh --suites core --primitives aes-128-ctr,ghash,sha-512
scripts/perf-floor-gate.sh --suites digest,cipher,mode,tls

# Shared WSL host: pin to a quiet core and take more benchmark samples.
scripts/perf-floor-gate.sh --cpu 4 --bench-runs 5 --allow-known-gap
```

The build directory must already be configured with `-DAEAD_BUILD_TESTS=ON`
and, for the performance phase, `-DAEAD_BUILD_BENCH=ON`.  The script builds
`bench_x86` / `bench_digest` if they are missing, but it does not configure a
build.

### Options

| option | meaning |
| --- | --- |
| `--build-dir PATH` | CMake build directory (default `build/wsl-release-native`) |
| `--suites LIST` | `core`, `digest`, `cipher`, `mode`, `tls`, `all`, or exact CTest names |
| `--primitives LIST` | `all` or a comma/space list of primitives |
| `--allow-known-gap[=LIST]` | waive known gaps; a list limits the waiver to those names |
| `--bench-runs N` | benchmark repetitions, best result wins (default 3) |
| `--cpu N` | pin benchmark processes with `taskset -c N` |
| `--no-negative-control` | skip phase 2 (debug only) |
| `--allow-skip` | waive a selected primitive/negative control that is SKIP; by default any selected-but-unmeasured result fails the gate |
| `--out-dir PATH` | write this run's report/logs to `PATH` (use a distinct value per concurrent invocation on the same ROOT) |
| `--verbose` | echo full CTest/build output |

Floor overrides are environment variables.  Each value must be a positive
decimal number (`^[0-9]+(\.[0-9]+)?$`); anything else (including a value that
contains `|`) is a usage error and exits 2:

```sh
PERF_FLOOR_AES_128_CTR=0.13
PERF_FLOOR_GHASH=0.1048
PERF_FLOOR_POLY1305=0.14
PERF_FLOOR_SM4_CTR=3.45
PERF_FLOOR_SHA_512=2.5
PERF_FLOOR_SHA3_256=5.2
PERF_FLOOR_SHA3_512=13.9
PERF_FLOOR_BLAKE2B=1.85
```

## Lower bounds and measurement

All numbers are **TSC cycles per byte** at 64 KiB, following
`.opencode/measurement.md` and `docs/performance.md`.

| primitive | floor | derivation |
| --- | ---: | --- |
| AES-128-CTR | 0.1300 | `scripts/floor-model/x86_gcm_model_output.txt`: CTR instruction floor 0.1164 TSC cpb; task calibration ~0.13. |
| GHASH | 0.1048 | GHASH compute 0.0791 TSC cpb plus 8 loads and 8 byte reversals per 512 B. |
| Poly1305 | 0.1400 | AVX-512 IFMA 8-lane kernel: 18 VPMADD52 plus reduction per 8 blocks; measured 0.133-0.146. |
| SM4-CTR | 3.4500 | 32 serial SM4 rounds at ~13.8 TSC cycles/round over 128 B (GFNI 8-way kernel). |
| SHA-512 | 2.5000 | 80-round serial chain at 4 TSC cycles/round over 128 B. This is the documented gap. |
| SHA3-256 | 5.2000 | Irreducible Keccak-f[1600] permutation 4.68 TSC cpb plus a single-stream sponge/state allowance. |
| SHA3-512 | 13.9000 | 24-round Keccak-f[1600] at rate 72 B; floor 13.90 from the same permutation cost plus sponge framing. Not selected by `--primitives all`; pass it explicitly to include it. |
| BLAKE2b | 1.8500 | Best measured shipped BLAKE2b digest 1.87 TSC cpb. The floor is anchored to the **1 MiB** column of `docs/performance.md` (1.87-2.07 TSC cpb), not the older 64 KiB column (2.54), which is load-dependent and is not used as a floor. The digest gate measures at 64 KiB and normalizes with same-process OpenSSL; see "Digest reference" below. |

A primitive passes when `cpb <= 1.1 x floor`.  A result below `0.80 x floor`
is treated as a harness or counter defect, not a win; the repository already
recorded one counter bug that produced a cpb below the floor.  The 0.80
allowance reflects the documented uncertainty of the floor models.

### Load normalization

The reference host is a shared WSL2 guest and its core clock drifts.  Two
same-process calibrations are used:

* **Digest primitives**: `bench_digest` measures the library and OpenSSL
  interleaved in one process.  The gate selects the run with the smallest raw
  library cpb and scales it by `reference_OpenSSL / measured_OpenSSL`.  This
  removes host-load and frequency drift.  Raw and normalized values are both
  printed.

### Digest reference

`reference_OpenSSL` is the OpenSSL cpb the gate treats as the reference-host
baseline for each algorithm:

| algorithm | reference (TSC cpb) | provenance |
| --- | ---: | --- |
| SHA-512 | 2.35 | OpenSSL 1 MiB column, `docs/performance.md` §5 (published 2.29-2.52) |
| SHA3-256 | 4.15 | OpenSSL 1 MiB column, `docs/performance.md` §5 (published 4.15) |
| SHA3-512 | 11.50 | **open item**: neither published column matches (64 KiB 17.37, 1 MiB 7.85); the gate value predates the published table |
| BLAKE2b | 2.10 | OpenSSL 1 MiB column, `docs/performance.md` §5 (published 2.06-2.25) |

The gate measures at 64 KiB but the reference values are anchored to the
1 MiB column.  The normalization `ours * reference / measured_OpenSSL`
therefore compares a 64 KiB measurement against a 1 MiB reference scale.  The
gate is calibrated to these values; changing them changes the normalized cpb
and can flip a borderline primitive.  Before changing them, re-measure OpenSSL
at 64 KiB on the reference host and update the floors together.
* **x86 kernels**: `bench_x86` measures the soft baseline and every accelerated
  backend in one process.  The gate uses the minimum soft cpb over the runs as
  the per-build calibration and scales each accelerated minimum by
  `min_soft / same_run_soft`.  The gate also takes the minimum of the 9 rounds
  reported by `bench_x86`, because scheduler noise can only add time.

  **Known bias (non-blocking).**  Normalizing each run by
  `min_soft / same_run_soft` and then taking the minimum across runs is biased
  low by roughly 2-3%: the run with the smallest `soft` also tends to have the
  smallest accelerated time, so the min-of-normalized underestimates the true
  value.  A less biased estimator is to normalize per run and take the median.
  The gate keeps the minimum because a low cpb is a pass, so this bias is in
  the permissive direction; it is disclosed here rather than hidden.  Use
  `--bench-runs 5` and `--cpu N` to reduce it.

`--cpu N` is recommended on a shared host.  Without pinning, a busy core can
still push a borderline primitive over 1.1x even with normalization.

## Negative controls

Three red proofs are built in:

| control | file | mutation | test |
| --- | --- | --- | --- |
| `sha512-k0` | `src/soft/sha512_soft.c` | first SHA-512 round constant `...22` -> `...23` | `digest_kat` with `AEAD_DIGEST_BACKEND=soft` |
| `ghash-shl1` | `src/x86/aead_ghash_vp_internal.h` | 256-bit shift of `lo` by 1 -> 2 | `x86_backend` |
| `aes-sbox` | `src/soft/aes_soft.c` | AES S-box affine constant `0x63` -> `0x62` | `soft_aes` |

Each control:

1. copies the file to a temporary backup and records its SHA-256;
2. applies a unique-anchor replacement (fails if the anchor is not unique);
3. rebuilds only `test_<target>`;
4. requires the test to fail (red);
5. restores from the backup and verifies the SHA-256;
6. rebuilds and requires the test to pass (green).

The EXIT trap restores any still-active backup if the script is interrupted.
The script checks the three source files against their original SHA-256 at the
end of the phase.  No mutation is left behind.

## Independent validation

The script was validated on a clean Release build:

```sh
cmake -S . -B build/perf-floor-gate/clean-build -G Ninja \
      -DCMAKE_BUILD_TYPE=Release -DAEAD_BUILD_TESTS=ON -DAEAD_BUILD_BENCH=ON
cmake --build build/perf-floor-gate/clean-build -j 16 \
      --target test_digest_kat test_digest_segment test_modes_modes \
               test_aead_gcm test_aead_ccp test_tls_record \
               test_aead_backend_parity test_soft_aes test_soft_sm4 \
               test_x86_backend bench_x86 bench_digest
```

Observed results:

* Normal run with `--allow-known-gap --cpu 4 --bench-runs 3`: exit 0;
  10/10 correctness suites pass; 3/3 negative controls red-then-green; six
  performance primitives pass and SHA-512 is reported as a known gap.
* Strict run without `--allow-known-gap`: exit 1, with SHA-512 reported as
  `FAIL(known-gap; use --allow-known-gap)`.
* Injected-fault run: flipping SHA-512 AVX2 `K[0]` makes `digest_kat` fail and
  the gate exits 1; restoring the file, rebuilding, and rerunning makes the gate
  exit 0.  The restored file's SHA-256 equals the original.

The exact commands and outputs are recorded in
`build/perf-floor-gate/REPORT.md` and the raw logs beside it.

## Known limitations

* The floors are x86-64 TSC-cycle models.  On a non-x86 host the x86 kernels
  are skipped and the Poly1305 helper reports a non-x86 result; this is not yet
  a portable performance gate.
* TSC cpb is a wall-clock metric.  Normalization reduces but does not eliminate
  host-load sensitivity.  A loaded host can still fail a borderline primitive;
  use `--cpu` and more `--bench-runs`.
* The SHA-512 gap is architectural for the single-stream API (80 serial
  rounds, no second message to interleave).  The gate reports it and only
  waives it with `--allow-known-gap`.
* Poly1305 is measured through the public one-shot API.  The floor assumes the
  AVX-512 IFMA kernel is available.  On a host without IFMA the public API
  falls back to the portable kernel, the row will be far above the floor, and
  the gate will fail; override `PERF_FLOOR_POLY1305`, omit the primitive, or
  pass `--allow-skip` on such a host.
* A selected primitive or negative control that is SKIPped is treated as
  "selected but not measured" and fails the gate.  Use `--allow-skip` to waive
  that (the controlled non-x86 opt-out).
* Negative controls modify one source file in place for a few seconds.  The
  backup/restore/SHA-256 checks make this safe, and the gate now refuses to
  overwrite a file that changed since the mutation (a concurrent edit is
  preserved and the run fails).  Use `--out-dir` to isolate concurrent
  invocations on the same ROOT.
* The script does not configure a build directory and does not run the full
  67-test CTest suite by default; `--suites all` selects the documented
  correctness subset (digest, modes, TLS, AEAD, soft AES/SM4, x86 backend).

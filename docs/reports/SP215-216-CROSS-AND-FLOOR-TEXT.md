# SP215/SP216 — cross matrix re-verified; the floor-headroom gate failed on a *faster* run

**Date:** 2026-11-08
**Host:** AMD Ryzen 9 7945HX (Zen 4), gcc 13.3.0, loadavg 0.7–1.2 during the probes
**Scope:** verification only at first (SP215), then two floor-text defects in
`scripts/perf-floor-gate.sh` (SP216). No product code changed.

## SP215 — seven-platform cross build after the SP212 flag change

SP212/SP213/SP214 touched `CMakeLists.txt` and the gate script but only ever ran
the x86 trees. `maincross.sh` (rebuild every platform from scratch, tests ON) was
re-run; its own stdout was lost to the shell, so the verdict is derived from the
artefacts and logs (`.opencode/tmp/sp215_summary.sh`):

```
platform     cfg  lib  err    links  tests
aarch64      1    yes  0      84     220
arm32        1    yes  0      83     218
riscv64      1    yes  0      81     215
ppc64le      1    yes  0      81     215
s390x        1    yes  0      81     215
mips64       1    yes  0      81     215
loongarch64  1    yes  0      81     215
VERDICT: PASS
```

`build/sp215-cross-summary.txt`. The `_bmi.c` branch is x86-only, so this proves
the CMake edit did not break any other configure — not that their code changed.

## SP215 — Keccak cost re-measured (the old provenance was stale)

`scripts/probes/sha3-permutation-probe.c`, 2 000 000 permutations, min-of-11,
CPU 3, four runs: **BMI 491.35 / 491.74 / 493.38 / 500.23 / 538.45 ticks/perm**
(median 493; the 538 sample ran under load). The probe's own header and its
printed "gates currently" block still quoted the pre-SP174 floors 4.4000 /
13.9000; both are corrected to 4.3800 / 8.2800.

Fresh end-to-end numbers from the gate runs: sha3-256 4.114–4.129 cpb,
sha3-512 7.550–7.581 cpb, i.e. **implied 559–561 and 543 ticks/perm**.

**New fact, recorded because it inverts the old text:** before SP212 the
end-to-end implied cost sat ~9% *below* the isolated permutation (595.8 vs 663),
which the floor text read as "absorb is free". After `-funroll-loops` the
isolated permutation is the cheaper half (493 vs 559–561), so absorb and
hand-off now account for 10–14%. Consequence: no further single-permutation
micro-optimisation can close the remaining ~6% gap to OpenSSL; that would need a
hand-scheduled assembly kernel, which conflicts with R1's pure-C99 contract and
MSVC support. Direction closed on evidence, not on preference.

The design-point floors are **not** re-derived from these measurements: a floor
taken from a recent median is the prohibited observed-median rule (D-411 rule 3).
They now sit 6.07–6.47% (sha3-256) and 9.22–9.66% (sha3-512) above the
measurement, and `assert-floor-headroom.py` declares exactly that.

## SP216 — a legitimate design-point floor turned the gate red on a fast run

The first SP215 gate run measured sm4-ctr **0.660000** against its floor
0.6644 — 0.67% *better*. `assert-floor-headroom.py` then reported:

```
RESULT: FAIL -- 1 floor(s) sit above the measurement with no
design-point justification:
  sm4-ctr      floor 0.6644 > measured 0.660000 (+0.67%), unexplained
```

(`build/sp215-headroom.txt`.) The classification rule is: a floor above the
measurement is a declared design point only if its source text carries a
design-point token **and** a `REPRODUCE` instruction. sm4-ctr's text derived the
three-chain model and named the probe, but never said "Reproduce", so a *better*
measurement produced a red gate — the mirror image of SP173's false negatives.

**Fix (data + invariant, not a classifier relaxation):**
- sm4-ctr's floor source now ends with
  `Reproduce: scripts/probes/sm4-ctr-floor-probe.c (block kernel, 48-block
  batches) plus tests/x86/bench_x86 row sm4-ctr at 65536 B.`
- The producer's own selftest (`perf-floor-gate.sh --selftest`) now checks the
  invariant for every canonical primitive: **if a floor source claims a design
  point it must name a reproducer**. Coverage checks went 49 → 56.

**Red proof** (`.opencode/tmp/sp216_mut.sh`): strip that sentence again →

```
  FAIL  reproducible  sm4-ctr      design point has no Reproduce instruction
SELFTEST: FAIL -- 1 of 56 coverage checks broke
```

restore → `SELFTEST: ALL PASS -- 56/56`, gate sha256 back to `f88ff7f0…`.

**Green:** gate `SUMMARY: PASS` (8/8 performance rows), consumer
`RESULT: PASS` on the regenerated report, and the six floor/perf CTests pass
(`perf_floor_headroom`, `perf_floor_selftest`, `floor_model`,
`perf_relative_baseline`, `perf_relative_baseline_selftest`,
`perf_floor_gate_selftest`).

## Latent case of the same class (recorded, not papered over)

blake2b's floor (1.8500) is an **observation** ("best measured shipped"), not a
model. If a faster machine lands below it, the consumer will report UNSOURCED
and the gate will fail — the same shape as sm4-ctr. It is deliberately *not*
labelled a design point (that would be a false declaration and would make the
consumer accept it silently), and the source text now says so, with a reproducer
and the instruction that the fix is to derive a model or re-measure
deliberately, never to widen the floor (D-411 rule 3). An earlier draft of that
note contained the literal token "design-point", which made
`is_design_point()` return True for an observation — caught and reworded before
it shipped (`blake2b design_point=False` verified).

## Reproduce

```
bash .opencode/tmp/maincross.sh
bash .opencode/tmp/sp215_summary.sh
gcc -O2 -Iinclude -o .opencode/tmp/sha3-perm-probe \
    scripts/probes/sha3-permutation-probe.c build-deliver/libaead.a
taskset -c 3 .opencode/tmp/sha3-perm-probe
bash scripts/perf-floor-gate.sh --build-dir build-deliver --allow-known-gap
python3 scripts/assert-floor-headroom.py build/perf-floor-gate/REPORT.md
bash .opencode/tmp/sp216_mut.sh
```

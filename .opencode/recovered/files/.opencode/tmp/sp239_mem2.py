import io

p = '.opencode/memory.md'
s = io.open(p, encoding='utf-8', newline='').read()

bullets = (
    "- **All five `scripts/probes/` probes compile and run today, and the floor-model text they "
    "support is consistent with fresh readings.** sha3-permutation-probe measured BMI 504.28 "
    "ticks/perm (inside the SP215 band 491-538, median 493) and avx512 784.25; its own output "
    "implies 595.68 / 596.16 ticks/perm for the sha3-256 / sha3-512 floors, agreeing to 0.08% — "
    "exactly the \"both floors share one design point\" claim. sm4-ctr-floor-probe measured "
    "9.58 cyc/block against the 10.63 model (-9.9%, so the model stays a lower bound). "
    "sm4-round-cost-probe measured 16.6 cycles/round with sbox+L() at 59%. All five floor-model "
    "Python scripts and `x86_microbench.c` exit 0, and `floor_model` passes 1/1 (SP239).\n"
    "- **`scripts/probes/sm4-round-cost-probe.c` requires `-mavx512vl` (`_mm_rol_epi32` is an "
    "AVX-512VL intrinsic); building without it fails with \"target specific option mismatch\" and "
    "a stale binary in `.opencode/tmp/` silently runs instead.** The probe's own header documents "
    "this (D-317 family, hit before as SP196). When a probe fails to build, check its header for "
    "the documented flags before improvising — and never trust a run whose binary you did not "
    "just rebuild (SP239).\n"
)

marker = "- **Every ctest invocation overwrites"
i = s.index(marker)
j = s.find("\n- **", i + 1)
if j == -1:
    s = s.rstrip("\n") + "\n" + bullets
else:
    s = s[:j] + "\n" + bullets + s[j + 1:]

io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('memory.md updated')


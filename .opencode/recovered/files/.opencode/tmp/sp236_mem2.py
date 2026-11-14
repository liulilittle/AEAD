import io

p = '.opencode/memory.md'
s = io.open(p, encoding='utf-8', newline='').read()

bullets = (
    "- **Wiring the tree-coverage gate into `build-all.sh` paid off immediately: the first full "
    "run had all 12 earlier stages green, but the gate reported 1 GAP and exit 1 because the "
    "pipeline itself had overwritten two trees' LastTest.log.** A gate that only runs when "
    "remembered is not a gate; stage 13 of `build-all.sh` now runs in every mode including "
    "`--quick` (a tree silently ceasing to be executed is exactly the regression nothing else "
    "sees), with `--no-tree-coverage` as the explicit opt-out (SP236).\n"
    "- **A matrix TIMEOUT is not a test failure until you check the exit code of the cell "
    "re-run in isolation.** `aead_openssl_diff` reported TIMEOUT on qemu but exits 0: native "
    "33.4 s becomes 190-202 s under qemu-user (5.7x on bignum-heavy OpenSSL paths), over the "
    "matrix's 120 s blanket budget. The `SLOW` expect rule (already used for SLH-DSA) excuses "
    "only the timeout; a crash or FAILED line still fails. Removing the rule turned 7 cells red "
    "and restoring it turned them green (SP236, D-488).\n"
    "- **A test that calls an ISA kernel directly must gate on `aead_cpu_has()` itself — the "
    "dispatcher does not protect the test.** `pq_simd_keccak_x4_tiers` called "
    "`aead_pq_keccakf1600_x4_avx512vl()` unconditionally, so qemu's Haswell/Skylake/`max` models "
    "(whose CPUID reports avx512vl=0 while the dispatcher correctly picks tier 1) trapped on an "
    "EVEX `vmovdqa64 %ymm25`. It also lacked an AVX2 gate, so qemu64/Nehalem trapped too. "
    "Removing either gate in a mutation made the corresponding qemu CPU exit 132; restoring "
    "both made native and all qemu CPUs pass, with the VL kernel genuinely exercised natively "
    "(tier=2, 9/9, 0 skips) (SP236, D-489).\n"
    "- **\"No accelerated backend available\" is a skip condition, not an assertion failure.** "
    "`test_aead_gcm`'s fused-size-gate test asserted the key's backend is not soft after forcing "
    "AUTO; on CPUs without AES-NI/VAES the library correctly falls back to soft, so the "
    "assertion failed on qemu64/Nehalem. Treating an unsupported environment as a defect hides "
    "real failures. Skip with a printed reason instead; verify the accelerated path still runs "
    "by confirming 0 skips natively (SP236, D-491).\n"
    "- **`test_constant_time` can fail intermittently inside the qemu matrix while passing "
    "reliably in isolation.** Two full matrix runs each produced exactly one `FAIL(1)` cell and "
    "the cell differed between runs (qemu64/soft, then Westmere/soft); the same cell passed "
    "8/8 and 6/6 when run alone, and `--log` showed `harness: 4 run, 3 passed` (a real case "
    "failure, not a crash). The Welch t-test is load-sensitive — `tests/modes/CMakeLists.txt` "
    "already gives ctest a `RESOURCE_LOCK timing_measurements` for exactly this reason, but the "
    "matrix is a separate process that cannot see it. A per-cell `flock` in the matrix "
    "serialises the test against itself yet still flakes under host load; eliminating it "
    "entirely would require either a quiet-period retry (risks masking a real leak) or a "
    "looser threshold (reduces detection power) — a verdict-rule change that needs a user "
    "decision (SP236, D-492).\n"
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


import io

p = '.opencode/memory.md'
s = io.open(p, encoding='utf-8', newline='').read()

bullets = (
    "- **The AEAD/cipher side has no analogue of the digest side's auto=0 blind spot: "
    "every platform latches its own hardware backend.** Probing each tree's "
    "`libaead.a` with that tree's own cross compiler under its emulator gives "
    "`BEST=gfni` on x86 and `arm-ce`/`arm-ce`/`riscv64`/`ppc64le`/`s390x`/`mips64`/"
    "`loongarch` on the seven cross targets, with the backend compiled=1 and "
    "avail=1 throughout. `aead_cpu_pick_best()` (src/core/aead_cpu.c:640-655) "
    "lists every backend, so no extra forced-backend case is needed here — unlike "
    "the digest tiers where ppc-sha, avx512, blake2-avx2 and md5-avx2 never win "
    "auto (SP225, D-472).\n"
    "- **A comment that contradicts the measured dispatch is a defect even when the "
    "behaviour is correct.** `src/core/aead_digest_internal.h` said MD5_AVX2's "
    "\"single-stream entry point is a scalar fallback\" and \"Nothing selects this "
    "id today\", while the auto dispatch log reads `MD5 -> md5-avx2` and "
    "`digest_auto_selection_liveness` asserts exactly that; `digest_api.c` "
    "documents the register-resident single-stream kernel. Corrected the comment "
    "to match measurement, behaviour untouched. When a kernel file exists, check "
    "the wiring and the tests before trusting any \"nothing selects it\" claim "
    "(SP226).\n"
    "- **`ctest -R <name>` returns rc=0 when nothing matches, so it can fake a "
    "green mutation result.** The test-case name from `AEAD_TEST(x)` is not a "
    "ctest entry; the entry was `digest_dispatch`. A first mutation run therefore "
    "reported the mutant as surviving when nothing had run at all. Treat "
    "\"No tests were found\" as an error, and always report which ctest entry and "
    "which case produced the verdict (SP226, D-474).\n"
)

marker = "- **A tier that never wins auto-selection"
i = s.index(marker)
j = s.find("\n- **", i + 1)
if j == -1:
    s = s.rstrip("\n") + "\n" + bullets
else:
    s = s[:j] + "\n" + bullets + s[j + 1:]

io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('memory.md updated')


import io

p = '.opencode/memory.md'
s = io.open(p, encoding='utf-8', newline='').read()

bullets = (
    "- **A Debug build can be red for three independent reasons, and the first is "
    "a compiler-header artefact rather than project code.** Rebuilding the stale "
    "Debug trees (LastTest from 10-28) showed `build-ssl3-debug` could not even "
    "compile: `rc2_body.inc` tripped `-Wsign-conversion` from GCC 13's own "
    "`<avx512fintrin.h>` (`__mmask16 __mask = 0xFFFF`), which a minimal TU "
    "reproduces at -O0 and not at -O1/O2/O3. Suppressed per-file, Debug-only, so "
    "Release keeps the full check. Never assume a warning located in `src/` is the "
    "project's fault — reproduce it minimally first (SP229).\n"
    "- **`set_source_files_properties(src PROPERTIES COMPILE_OPTIONS opt)` "
    "REPLACES the property; it does not append.** Using it to add "
    "`-Wno-sign-conversion` silently deleted `-mavx512f` from the RC2 translation "
    "units, surfacing as 35 `-Werror=psabi` / \"target specific option mismatch\" "
    "errors. The pre-existing SP4 suppression block had the same latent trap "
    "(harmless only because those files carry no per-file ISA options). Added "
    "`aead_append_file_option()` to read-then-append, used it in both places, and "
    "proved the ISA options still apply with `verify-isa-flags.sh` (SP229).\n"
    "- **Assertions about an optimized object must be guarded by "
    "`__OPTIMIZE__`, or Debug builds stay red with failures that look like "
    "regressions.** `gcm_fused_spills` asserts 300..800 zmm instructions and "
    "<= 63 spills (the kernel measures 1369 / 912 at -O0); `bench_basis` asserts "
    "a whole-call ratio below 1.0 against OpenSSL, which cannot hold at -O0. "
    "After guarding both, the Debug trees are green (ssl3-debug 124/124, "
    "c0-debug 121/121) while Release keeps the assertions live — verified by "
    "mutating the ceiling to 1, which fails Release (rc=8) and passes Debug "
    "(SP229).\n"
)

marker = "- **Proving a kernel is executed"
i = s.index(marker)
j = s.find("\n- **", i + 1)
if j == -1:
    s = s.rstrip("\n") + "\n" + bullets
else:
    s = s[:j] + "\n" + bullets + s[j + 1:]

io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('memory.md updated')


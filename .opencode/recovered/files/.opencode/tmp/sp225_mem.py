import io

p = '.opencode/memory.md'
s = io.open(p, encoding='utf-8', newline='').read()

bullets = (
    "- **A tier that never wins auto-selection has no test coverage at all, and "
    "\"the KAT passes\" says nothing about it.** Corrupting one SHA-256 round "
    "constant in `src/sp4/ppc64le_sha.c` left every ctest green, while the same "
    "KAT binary under `AEAD_DIGEST_BACKEND=ppc-sha` failed with `got == want`; "
    "ppc-sha is `auto=0` by contract (its single-stream entry does four times "
    "the work), so auto dispatch never selected it. The same blind spot existed "
    "on x86 for `avx512`, `blake2-avx2` and `md5-avx2` (all `auto=0`), while "
    "`riscv-zkn` (`auto=1`) already caught the mutation through the auto KAT. "
    "The fix runs the whole KAT binary with the tier forced — not `--filter`, "
    "which would skip recomputing every vector on that kernel — and asserts both "
    "directions: ISA present => tier selected; ISA absent => not selected. "
    "Mutations then went red on the new tests and green after restore on three "
    "architectures (SP225, D-472).\n"
    "- **An interrupted mutation can leave the source mutated, and a backup taken "
    "by the script may capture the corrupted file.** A host abort left "
    "`src/x86/sha3_avx512.c` holding the mutant constant, and the backup written "
    "at the start of that run had the identical sha256 — restoring from it would "
    "have fossilised the bug, and a re-run would have treated the mutant as "
    "baseline. Recovered using the byte-identical Keccak round-constant table in "
    "`src/x86/sha3_bmi.c` as the independent authority, deleted the tainted "
    "backup, then re-ran for a clean red/green log. Check `sha256sum backup "
    "current` before believing any \"restored\" claim (SP225, D-473).\n"
)

marker = "- **The kernel fingerprint hashes file bytes"
i = s.index(marker)
# insert after that bullet's paragraph (find the next "\n- **" or EOF)
j = s.find("\n- **", i + 1)
if j == -1:
    s = s.rstrip("\n") + "\n" + bullets
else:
    s = s[:j] + "\n" + bullets + s[j + 1:]

io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('memory.md bullets inserted')


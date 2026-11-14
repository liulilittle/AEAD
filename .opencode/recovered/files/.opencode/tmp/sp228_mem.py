import io

p = '.opencode/memory.md'
s = io.open(p, encoding='utf-8', newline='').read()

bullets = (
    "- **Proving a kernel is executed and proving its output is checked need two "
    "different mutations.** On s390x KIMD-SHA512, changing the CPACF block length "
    "(`nblocks*128u` -> `nblocks*64u`) makes qemu raise SIGILL (rc=132) inside "
    "`digest_sha2_fips180` — that proves the kernel is really called, but says "
    "nothing about whether the KAT would notice a wrong digest. Adding "
    "`state[0] ^= 1u;` after the KIMD call instead corrupts the result silently: "
    "the binary returns rc=1 naming exactly the multi-block SHA-512 cases "
    "(`digest_sha2_fips180` 4 checks, `digest_sha2_long_message` 4, "
    "`digest_million_a` 1) and ctest reports `digest_kat_s390x-kimd-sha512` "
    "Failed. Both mutants compiled with zero diagnostics and were restored "
    "byte-identically; the tree's digest suite is 26/26 green again (SP228, "
    "D-476).\n"
)

marker = "- **Standalone gates need re-verification"
i = s.index(marker)
j = s.find("\n- **", i + 1)
if j == -1:
    s = s.rstrip("\n") + "\n" + bullets
else:
    s = s[:j] + "\n" + bullets + s[j + 1:]

io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('memory.md updated')


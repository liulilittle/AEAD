import io

p = '.opencode/memory.md'
s = io.open(p, encoding='utf-8', newline='').read()

bullets = (
    "- **Test-layer execution coverage is now accounted for: 124 registered ctest names, "
    "140 names with a LastTest record, and ZERO registered tests never executed.** The sweep "
    "covers the 30 `build*` trees, requires ELF magic + execute permission for binaries, and "
    "reads each tree's `LastTest.log`. Three binaries initially looked unaccounted for but are "
    "deliberately unregistered and all pass when run directly: `test_aead_net` (ctest name is "
    "`net_echo`, needs `AEAD_BUILD_ASIO=ON`), `test_easy` (a bench artifact, 333 checks 0 "
    "failures) and `test_pq_slhdsa_be` (the s390x big-endian substitute that "
    "`tests/qemu-s390x.expect` deliberately SKIPs because it cannot finish under qemu-s390x; "
    "natively 4/4 in 4 s) (SP238).\n"
    "- **Two counting traps that produce false gaps in a test-coverage sweep: `build/` is a "
    "documents directory, and binary names are not ctest names.** Scanning only `build/` "
    "suggested `sp4_*` had never run, when in fact all three sp4 tests are recorded in 12 SP4 "
    "trees — the real trees are `build*`. And `test_aead_net` is registered as `net_echo`, "
    "while `digest_gate_${_tier}` / `digest_kat_${_ktier}` are CMake variable references whose "
    "real binary is `test_digest_kat`; `.c.o.d` build by-products also match `-name 'test_*'` "
    "and must be rejected by ELF magic (same criterion as the qemu-matrix discovery fix, "
    "D-490) (SP238).\n"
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


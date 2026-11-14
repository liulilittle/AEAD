import io

p = '.opencode/memory.md'
s = io.open(p, encoding='utf-8', newline='').read()

bullets = (
    "- **Standalone gates need re-verification after source changes, and their "
    "recorded self-hashes are the cheap first check.** After eight rounds of "
    "src/tests edits, all four recorded gate hashes still matched "
    "(verify-isa-flags 7fa34c53, perf-floor-gate 0b5db9d8, assert-floor-headroom "
    "65b5fac1, assert-relative-baseline 6a88be8d), and re-running the "
    "source-dependent ones held: verify-isa-flags PASS, check-doc-snippets "
    "11/9/0, perf-floor --selftest 56/56, qemu-cross-suite --selftest 7/7, "
    "check-missing 0, digest-ship-check 11 TUs 0/0. `qemu-sigill-selftest.sh` "
    "is a demonstration, not a gate — it exits 0 and its section-3 FAIL is the "
    "backend verifier correctly catching a deliberately AES-compiled probe "
    "(SP227).\n"
    "- **Nine gate scripts wrote their scratch directories and logs to WSL "
    "`/tmp`, violating the repo's hard \"no system TEMP\" rule.** Fixed to "
    "`\"$ROOT/.opencode/tmp/...\"` with `mkdir -p`, adding a `ROOT` definition "
    "where the script lacked one (tls1011-interop, tls1011-extra-interop, "
    "qemu-refused-selftest, qemu-sigill-selftest). Two of them also named the "
    "old path inside an `echo` documentation string — a path relocation must "
    "sweep those too. All ten pass `bash -n` and the affected gates reproduce "
    "their prior verdicts; `check-missing` was mutation-checked by declaring an "
    "undefined `AEAD_API` symbol (count 0 -> 1 naming the header and symbol -> 0 "
    "after restore) (SP227, D-475).\n"
)

marker = "- **The AEAD/cipher side has no analogue"
i = s.index(marker)
j = s.find("\n- **", i + 1)
if j == -1:
    s = s.rstrip("\n") + "\n" + bullets
else:
    s = s[:j] + "\n" + bullets + s[j + 1:]

io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('memory.md updated')


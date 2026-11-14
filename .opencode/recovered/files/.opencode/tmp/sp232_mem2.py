import io

p = '.opencode/memory.md'
s = io.open(p, encoding='utf-8', newline='').read()

bullets = (
    "- **Two TLS gates have a dead third phase: they reference Python generator scripts that "
    "do not exist anywhere in the repository.** `scripts/tls-legacy-gate.sh` and "
    "`scripts/sp5-tls-gate.sh` pass phases 1-2 (configure/build/ctest: 15/15 and 12/12) and "
    "then fail at `[3/3] vector freshness` because `gen_legacy_oracle.py`, "
    "`gen_tls10_vectors.py` and `gen_oracle_vectors.py` are missing — a repo-wide grep finds "
    "those names only in the two gates themselves, in a comment at `tests/api/CMakeLists.txt:53`, "
    "and in the four baked headers, and none of the 1181 backups contains them. Any gate that "
    "expects a file inside the build directory must be checked for *who produces it* "
    "(custom command / configure_file / copy); with no producer the branch is dead, and only an "
    "end-to-end run of the default path reveals it (SP232, D-481).\n"
    "- **Six scripts still wrote their scratch into WSL `/tmp` after the earlier cleanup: "
    "`perf-floor-gate.sh`, `verify-s390x-gate.sh`, the three `scripts/ed25519/*.sh` probes and "
    "`scripts/gen-kats.py`.** All now use `$ROOT/.opencode/tmp` with an explicit `mkdir -p`; "
    "`perf-floor-gate.sh --selftest` still reports 56/56 and `bash -n` is clean, so the move "
    "cost nothing. The remaining `/tmp` mentions are comments and the intentional `/tmp/nowhere` "
    "negative-test strings in `qemu-cross-suite.sh` (SP232).\n"
    "- **The `scripts/ed25519/*.sh` probes defaulted to `$ROOT/build`, which is a documents "
    "directory (ACCEPTANCE.md, AUDIT-*.md), not a CMake build tree** — so they failed at link "
    "time with `cannot find /mnt/f/AEAD/build/libaead.a`. The default is now "
    "`$ROOT/build-deliver`; `ct_negative_control.sh` then runs to EXIT=0 and its negative "
    "control genuinely detects the injected branch leak (`rounds flagged: 5/5`, FAILED). A "
    "default path is not validated by the directory existing — it is validated by the required "
    "artifact existing inside it (SP232, D-482).\n"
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


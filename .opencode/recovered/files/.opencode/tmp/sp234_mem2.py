import io

p = '.opencode/memory.md'
s = io.open(p, encoding='utf-8', newline='').read()

bullets = (
    "- **Sweeping `scripts/` for execution evidence found 15 of 79 scripts never run; the "
    "independent verification gates among them were `aead-mutation.sh`, `digest-mutation.sh`, "
    "`cross-arch-identity.sh`, `build-perf-usability.sh` and `test-async-usability.sh`.** "
    "Running the two mutation gates for the first time immediately exposed two defects, which is "
    "the strongest argument for this kind of sweep: gates that never run hide their own rot. "
    "Classification must separate *independent gates* (zero inbound references) from *helpers* "
    "(invoked indirectly, so their absence from the logs is expected) — of the 15, only 5 were "
    "real gates (SP234).\n"
    "- **A `/tmp`-violation scan must cover three forms: literal paths, `${TMPDIR:-...}` "
    "fallbacks, and bare `mktemp`/`mktemp -d`.** The earlier sweep matched only the first two and "
    "reported \"no real /tmp references left\" while 8 scripts still wrote into WSL `/tmp` via "
    "parameterless `mktemp`. The converse also matters: `mktemp \"$dir/.restore.XXXXXX\"` where "
    "`$dir` is already inside the repository is not a violation — do not flag on the presence of "
    "`mktemp` alone (SP234, D-483).\n"
    "- **Mutation anchors are source-text couplings and go silently stale when the source is "
    "refactored.** `digest-mutation.sh`'s MD5 mutation targeted a rotation-constant table that "
    "`src/soft/md5_soft.c` no longer contains (rounds are unrolled into `AEAD_MD5_S(F,a,b,c,d,k,s,rot)` "
    "calls), so the anchor matched 0 times and that mutation had never executed. Pick a "
    "*unique* anchor line and re-derive it after any refactor of the mutated file; the gate "
    "correctly distinguished \"anchor not found\" from \"mutation not detected\" and failed closed "
    "(SP234, D-484).\n"
    "- **A threshold-based dispatch creates a coverage blind spot: the streaming AEAD "
    "fragmentation test never reached the fused GCM kernel.** `src/aead/aead_gcm.c` requires the "
    "fused prefix to be >= 3584 bytes when the message has a tail, and the streaming path always "
    "keeps a tail, so a test whose longest case is 1024 bytes never executes `aead_gcm_vaes512`. "
    "The fix was to extend `g_lens` past the threshold and raise `FRAG_MAX` to match (without "
    "which every mode fails with `one-shot seal failed` because the buffers overflow). When a "
    "mutation red-proof is missing, run the *same* mutation against a different test to tell "
    "\"the test does not cover this path\" from \"the mutation has no effect\" (SP234, D-485).\n"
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


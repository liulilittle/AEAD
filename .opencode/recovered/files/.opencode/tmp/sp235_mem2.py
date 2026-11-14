import io

p = '.opencode/memory.md'
s = io.open(p, encoding='utf-8', newline='').read()

bullets = (
    "- **The last three never-executed gates all pass once runnable; `cross-arch-identity.sh` "
    "needed a stale arm32 path fixed first.** It hard-coded `build/arm32/libaead.a`, a directory "
    "no script produces (`build-wsl.sh` accepts only `native|aarch64`); the real arm32 deliver "
    "tree is `build-deliver-arm32`, whose toolchain flags (`-march=armv7-a -mfpu=neon "
    "-mfloat-abi=hard`) match the probe's compile flags exactly. After the fix the gate reports "
    "a64, armv7-qemu-max and armv7-qemu-cortex-a15 all IDENTICAL to x86-64. Every path a gate "
    "references must be traceable to a producer — convention-looking names like `build/<arch>` "
    "are the most dangerous (SP235, D-486).\n"
    "- **A mutation on dead code is an invalid mutation and looks exactly like a toothless "
    "gate.** The first attempt to mutation-test `cross-arch-identity.sh` edited "
    "`src/soft/sha256_soft.c`; the gate still reported IDENTICAL because x86 dispatches SHA-256 "
    "to SHA-NI (`sha256_shani.c`) and the soft file never runs. Prefer targets with **no "
    "accelerated kernel** — Ascon-Hash lives in `src/soft/digest_api.c` with no `src/x86/` "
    "counterpart, and the probe really does hash `AEAD_DIGEST_ASCON_HASH256`, so mutating its "
    "round constant (`0xf0`→`0xf1` in `aead_ascon_internal.h`) changed real output: the gate "
    "went EXIT=1 with all three configs DIFFERS, and back to EXIT=0 IDENTICAL after restore. "
    "When a mutation does not turn the test red, suspect the mutation before the gate (SP235, "
    "D-487).\n"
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


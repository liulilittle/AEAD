#!/usr/bin/env bash
# run_sp241_checks.sh -- post-restore SP241 verification checklist, in order.
# Prereq: F:\AEAD (or /mnt/f/AEAD under WSL) is restored WITH the SVE2 kernel
# (src/arm/sve2_kernels.c containing aead_arm_sve2_sha256_blocks).
#
# Steps (each stops the chain on failure; nothing here deletes anything):
#   1. apply_sp241.py            idempotently lands test + header decl + CMake entries
#   2. cross-build the aarch64 tree clean
#   3. run the 4 arm_sve2_sha256 ctest entries (capture HWCAP2 line)
#   4. objdump the SVE kernel object: non-zero sv*/xar count (ISA path is in the binary)
#   5. mutation red->green: corrupt one SVE_SIG rotate -> force_sve RED -> restore -> GREEN
#   6. native build-deliver full ctest + perf-floor-gate fingerprint regen (any src/ edit)
#
# Usage (WSL side):  bash run_sp241_checks.sh [AEAD_ROOT]
set -u
ROOT="${1:-/mnt/f/AEAD}"
RECV="$ROOT/.opencode/sp241-recovery"
fail() { echo "STOP: $*"; exit 1; }

echo "== [1/6] apply SP241 deliverables (idempotent) =="
python3 "$RECV/apply_sp241.py" "$ROOT" || fail "apply_sp241.py did not run"
[ -e "$ROOT/src/arm/sve2_kernels.c" ] || fail "src/arm/sve2_kernels.c missing -- wrong tree"
grep -q 'aead_arm_sve2_sha256_blocks' "$ROOT/src/arm/sve2_kernels.c" \
  || fail "kernel body missing aead_arm_sve2_sha256_blocks -- this tree predates the SVE2 work; SP241 needs the SVE2-era tree"

echo; echo "== [2/6] configure+build the aarch64 cross tree =="
cd "$ROOT" || exit 1
if [ ! -d build-deliver-aarch64/CMakeFiles ]; then
  cmake -S . -B build-deliver-aarch64 \
    -DCMAKE_TOOLCHAIN_FILE=cmake/toolchain-aarch64-linux-gnu.cmake \
    -DCMAKE_BUILD_TYPE=Release -DCMAKE_CROSSCOMPILING_EMULATOR="qemu-aarch64;-L;/usr/aarch64-linux-gnu" \
    || fail "aarch64 configure failed"
fi
cmake --build build-deliver-aarch64 --target test_arm_sve2_sha256 -j8 2>&1 | grep -iE 'error|warning' \
  && fail "cross build not clean (0 error 0 warning required)" || echo "cross build clean"

echo; echo "== [3/6] the 4 ctest entries =="
cd build-deliver-aarch64 || exit 1
# -V prints each test's stdout (the HWCAP2 line); without it a passing test is silent.
ctest -R '^arm_sve2_sha256' -V 2>&1 | tee /tmp/sp241-ctest.log \
  | grep -E 'Test #|Passed|Failed|raw HWCAP2'
grep -qE '100% tests passed, 0 tests failed' /tmp/sp241-ctest.log \
  || fail "arm_sve2_sha256 ctest not all green"
grep -q 'raw HWCAP2=0x' /tmp/sp241-ctest.log \
  && grep -q 'sve2_available=1' /tmp/sp241-ctest.log \
  || fail "HWCAP2/SVE2 gate line not captured -- -cpu max must expose SVE2 (bit 1)"

echo; echo "== [4/6] objdump SVE-instruction proof on the kernel object =="
OBJ=$(find "$ROOT/build-deliver-aarch64" -name 'sve2_kernels.c.o' | head -1)
[ -n "$OBJ" ] || fail "sve2_kernels.c.o not found under the cross build"
N=$(aarch64-linux-gnu-objdump -d "$OBJ" | grep -cE '\b(xar|revb|ld1w|st1w|ptrue|movprfx|whilelo|sel|rdvl|index|dupm|cntb|cntw|decw|incw|ptrue)[a-z0-9_]*\b')
echo "SVE mnemonic sites in $OBJ: $N"
[ "$N" -gt 0 ] || fail "0 SVE instructions in the kernel object -- the +sve2 TU did not compile the SVE path (cf. memory.md green-KAT-does-not-prove-ISA-compiled-in)"

echo; echo "== [5/6] mutation red->green on the SVE schedule =="
K="$ROOT/src/arm/sve2_kernels.c"; BAK="$ROOT/.opencode/backups/sve2_kernels.c.sp241mut"
cp "$K" "$BAK"
# corrupt the message schedule: swap SIG0's rotate operand 11 -> 6 (builds wrong w[16..63])
python3 - "$K" <<'PY'
import sys
p = sys.argv[1]
s = open(p).read()
old = "SVE_SIG0(x, pg)"
mut = s.replace("svxar_n_u32((x), SVE_ROTR32(pg, (x), 11), 7)",
                "svxar_n_u32((x), SVE_ROTR32(pg, (x), 6), 7)")
assert mut != s, "mutation did not apply"
open(p, "w").write(mut)
print("mutant applied: SIG0 rotr 11 -> 6")
PY
cmake --build "$ROOT/build-deliver-aarch64" --target test_arm_sve2_sha256 -j8 >/dev/null 2>&1
RED=$(cd "$ROOT/build-deliver-aarch64" && ctest -R '^arm_sve2_sha256_force_sve' 2>&1 | grep -c 'Passed')
[ "$RED" -eq 0 ] || fail "mutation did NOT turn the KAT red -- the test is not actually exercising the mutated path"
echo "mutation RED as required"
cp "$BAK" "$K"; rm -f "$BAK"
cmake --build "$ROOT/build-deliver-aarch64" --target test_arm_sve2_sha256 -j8 >/dev/null 2>&1
cd "$ROOT/build-deliver-aarch64"
ctest -R '^arm_sve2_sha256' >/dev/null 2>&1 || fail "post-restore not green"
echo "mutation restored, GREEN again"

echo; echo "== [6/6] native build-deliver C0 + perf-floor-gate fingerprint regen =="
cd "$ROOT" || exit 1
[ -d build-deliver ] || fail "native build-deliver tree missing after restore -- reconfigure it first"
cmake --build build-deliver -j8 2>&1 | grep -ciE 'error|warning' | grep -vx 0 \
  && fail "native build not 0 error 0 warning"
cd build-deliver && ctest 2>&1 | grep -E 'tests passed|tests FAILED' \
  || fail "native ctest not green"
cd "$ROOT" || exit 1
scripts/perf-floor-gate.sh --build-dir build-deliver --allow-known-gap 2>&1 | grep -E 'SUMMARY: PASS' \
  || fail "perf-floor-gate fingerprint regen did not PASS"

echo; echo "ALL SP241 CHECKS GREEN -- then do the W8 four-file sync + build/SP241 report."


#!/usr/bin/env bash
#
# Red/green proof for the SLOW expectation type in scripts/qemu-matrix.sh.
#
# SLOW exists for tests whose native runtime (~9 min for FIPS-205 SLH-DSA) cannot
# fit any sane per-case timeout once qemu-user adds a 5-10x factor.  A timeout is
# reported as SLOW(expected) and does NOT fail the gate; any other outcome is
# judged normally, so a test that starts crashing is still caught.
#
# Builds two probe binaries outside the repository:
#   test_slow_probe     sleeps 5 s        -> times out under --timeout 1
#   test_slow_crash     raises SIGSEGV immediately
#
# Then runs the matrix twice:
#   A. with a manifest declaring SLOW for both -> the timeout is SLOW(expected)
#      and passes; the crash is SIGSEGV and still fails, proving SLOW does not
#      mask a real defect.
#   B. without any manifest -> the timeout is TIMEOUT and fails.
#
# The script asserts on the actual verdict lines, so a regression in the SLOW
# implementation fails the selftest.
#
set -u
cd "$(cd "$(dirname "$0")/.." && pwd)" || exit 1

W=/tmp/slow-probe
rm -rf "$W"
mkdir -p "$W/bin"

HARNESS=build/wsl-release-native/tests/libaead_test_harness.a
[ -f "$HARNESS" ] || { echo "error: harness archive missing; run build-wsl.sh release native" >&2; exit 3; }

cat > "$W/driver.c" <<'EOF'
#include "runner.h"

#include <stdlib.h>
#include <string.h>
#include <unistd.h>

AEAD_TEST(slow_probe)
{
    const char *mode = SLOW_MODE;

    if (strcmp(mode, "crash") == 0) {
        volatile int *p = (int *)0;
        *p = 1;                 /* SIGSEGV */
        return;
    }
    /* "slow": outlive any short per-case timeout. */
    sleep(5);
    AEAD_CHECK(1);
}
EOF

for m in slow crash; do
    gcc -O2 -std=c99 -I tests/harness -DSLOW_MODE="\"${m}\"" \
        -o "$W/bin/test_slow_${m}_probe" "$W/driver.c" "$HARNESS" || exit 1
done

# Only the slow probe is declared SLOW.  The crash probe is deliberately NOT
# declared: SLOW must absorb a timeout, not a crash, so the crash has to fail.
X86_ALL="qemu64,Nehalem,Westmere,Haswell,Skylake-Client,Skylake-Server,max"
cat > "$W/expect.txt" <<EOF
test_slow_slow_probe   ${X86_ALL}  SLOW
EOF

FAILURES=0
check() {
    local label="$1" expected="$2" actual="$3"
    if [ "${actual}" = "${expected}" ]; then
        printf '  OK    %-46s %s\n' "${label}" "${actual}"
    else
        printf '  FAIL  %-46s expected "%s", got "%s"\n' "${label}" "${expected}" "${actual}"
        FAILURES=$((FAILURES + 1))
    fi
}

matches() {  # matches <text> <extended-regex>
    printf '%s\n' "$1" | grep -cE "$2" || true
}
rows_of() {  # rows_of <output> <probe-name>
    printf '%s\n' "$1" | grep -E "test_slow_$2" || true
}

# 2 probes x 7 CPUs x 1 backend = 14 rows.
echo "== A. manifest declares SLOW for both probes (--timeout 1)"
OUT_A="$(AEAD_QEMU_EXPECT="$W/expect.txt" \
    ./scripts/qemu-matrix.sh --native-build "$W/bin" --arm-build /nonexistent \
    --backends soft --only slow --timeout 1 2>&1)"
RC_A=$?
printf '%s\n' "${OUT_A}" | grep -E 'test_slow_' | sed 's/^/  /'
echo "  exit=${RC_A}"
echo

A_SLOW="$(rows_of "${OUT_A}" slow_probe)"
A_CRASH="$(rows_of "${OUT_A}" crash_probe)"

check "slow probe -> SLOW(expected) x7"   "7" "$(matches "${A_SLOW}" 'SLOW\(expected\)')"
check "crash probe is not absorbed x7"     "7" "$(matches "${A_CRASH}" 'SIGSEGV|TIMEOUT|FAIL')"
check "run fails overall (crash)"         "1" "${RC_A}"

echo
echo "== B. control run without a manifest"
OUT_B="$(AEAD_QEMU_EXPECT=/dev/null \
    ./scripts/qemu-matrix.sh --native-build "$W/bin" --arm-build /nonexistent \
    --backends soft --only slow --timeout 1 2>&1)"
RC_B=$?
printf '%s\n' "${OUT_B}" | grep -E 'test_slow_' | sed 's/^/  /'
echo "  exit=${RC_B}"
echo

B_SLOW="$(rows_of "${OUT_B}" slow_probe)"

check "no SLOW verdicts without a manifest" "0" "$(matches "${OUT_B}" 'SLOW\(')"
check "slow probe is a plain TIMEOUT x7"   "7" "$(matches "${B_SLOW}" 'TIMEOUT')"

echo
echo "== C. SLOW declared for the crash probe: a crash must NOT be absorbed"
cat > "$W/expect_crash.txt" <<EOF
test_slow_crash_probe  ${X86_ALL}  SLOW
EOF
OUT_C="$(AEAD_QEMU_EXPECT="$W/expect_crash.txt" \
    ./scripts/qemu-matrix.sh --native-build "$W/bin" --arm-build /nonexistent \
    --backends soft --only crash --timeout 5 2>&1)"
RC_C=$?
printf '%s\n' "${OUT_C}" | grep -E 'test_slow_' | sed 's/^/  /'
echo "  exit=${RC_C}"
echo

C_CRASH="$(rows_of "${OUT_C}" crash_probe)"

check "crash never SLOW-expected"         "0" "$(matches "${C_CRASH}" 'SLOW\(expected\)')"
check "crash judged normally (SIGSEGV) x7" "7" "$(matches "${C_CRASH}" 'SIGSEGV')"
check "run fails overall (crash)"        "1" "${RC_C}"

echo
if [ "${FAILURES}" -ne 0 ]; then
    echo "RESULT: FAIL (${FAILURES} assertion(s))"
    exit 1
fi
echo "RESULT: PASS -- SLOW(expected) absorbs timeouts; crashes still fail"
exit 0

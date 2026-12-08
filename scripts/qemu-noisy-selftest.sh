#!/usr/bin/env bash
#
# Red/green proof for the NOISY expectation type in scripts/qemu-matrix.sh.
#
# NOISY exists for statistical timing tests (dudect / Welch t-test) whose
# verdict can flip under scheduler or emulation noise even though the code is
# correct: a FAIL is retried once (after --noisy-delay) and a pass on the retry
# is absorbed as NOISY(retry-pass), while a genuine defect reproduces and stays
# FAIL.  See tests/modes/test_constant_time.c:62-73 and D-492-c.
#
# Builds four probe binaries outside the repository:
#   test_noisy_flaky_probe    fails on its FIRST invocation, passes from the
#                             second on -> row 1 is NOISY(retry-pass), rows
#                             2..14 are PASS (the retry follows the failure)
#   test_noisy_always_probe   always fails     -> NOISY(still-fail), run FAILS
#   test_noisy_pass_probe     always passes    -> PASS
#   test_noisy_crash_probe    raises SIGSEGV   -> NOISY(still-fail); never
#                                                  absorbed (a crash is not noise)
#
# The flaky counter file sits next to the binary; the matrix runs one probe's
# rows back to back, so the first row fails and its retry passes, and every
# later row is already past the counter.
#
# Then runs the matrix twice:
#   A. with a manifest declaring NOISY for all four -> flaky absorbed, the run
#      FAILS only on always + crash.
#   B. without any manifest -> flaky is a plain FAIL(1) on row 1 and the run
#      still fails; proves the NOISY logic is what changes the verdict.
#
# The script asserts on the actual verdict lines, so a regression in the NOISY
# implementation fails the selftest.
#
set -u
cd "$(cd "$(dirname "$0")/.." && pwd)" || exit 1

W=/tmp/noisy-probe
rm -rf "$W"
mkdir -p "$W/bin"

HARNESS=build/wsl-release-native/tests/libaead_test_harness.a
[ -f "$HARNESS" ] || { echo "error: harness archive missing; run build-wsl.sh release native" >&2; exit 3; }

# The flaky probe needs to know its own counter path; the matrix gives us no
# argv, so the binary reads it from an env var the wrapper cannot set (the
# matrix would have to forward it).  Instead the counter path is compiled in
# via -D, one binary per probe.
cat > "$W/driver.c" <<'EOF'
#include "runner.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifndef NOISY_MODE
#define NOISY_MODE "pass"
#endif
#ifndef NOISY_COUNTER
#define NOISY_COUNTER "/tmp/noisy-counter"
#endif

AEAD_TEST(noisy_probe)
{
    const char *mode = NOISY_MODE;

    if (strcmp(mode, "crash") == 0) {
        volatile int *p = (int *)0;
        *p = 1;                 /* SIGSEGV */
        return;
    }
    if (strcmp(mode, "always") == 0) {
        AEAD_CHECK_MSG(0, "deliberate NOISY failure");
        return;
    }
    if (strcmp(mode, "flaky") == 0) {
        FILE *f;
        long n = 0;
        f = fopen(NOISY_COUNTER, "r");
        if (f) { if (fscanf(f, "%ld", &n) != 1) n = 0; fclose(f); }
        n++;
        f = fopen(NOISY_COUNTER, "w");
        if (f) { fprintf(f, "%ld\n", n); fclose(f); }
        AEAD_CHECK_MSG(n >= 2, "deliberate NOISY flaky failure");
        return;
    }
    AEAD_CHECK(1);
}
EOF

for m in flaky always pass crash; do
    gcc -O2 -std=c99 -I tests/harness \
        -DNOISY_MODE="\"${m}\"" -DNOISY_COUNTER="\"$W/bin/${m}.counter\"" \
        -o "$W/bin/test_noisy_${m}_probe" "$W/driver.c" "$HARNESS" || exit 1
    printf '0\n' > "$W/bin/${m}.counter"
done

X86_ALL="qemu64,Nehalem,Westmere,Haswell,Skylake-Client,Skylake-Server,max"
cat > "$W/expect.txt" <<EOF
test_noisy_flaky_probe   ${X86_ALL}  NOISY
test_noisy_always_probe  ${X86_ALL}  NOISY
test_noisy_pass_probe    ${X86_ALL}  NOISY
test_noisy_crash_probe   ${X86_ALL}  NOISY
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

count_of() {
    printf '%s\n' "$1" | grep -cF "$2" || true
}

# 4 probes x 7 CPUs x 2 backends = 56 rows.
echo "== A. manifest declares NOISY for all four probes"
# Reset every counter so the flaky probe fails on its first invocation again
# (the counter file survives across selftest runs).
for m in flaky always pass crash; do printf '0\n' > "$W/bin/${m}.counter"; done
OUT_A="$(AEAD_QEMU_EXPECT="$W/expect.txt" \
    ./scripts/qemu-matrix.sh --native-build "$W/bin" --arm-build /nonexistent \
    --backends soft,auto --only noisy --noisy-delay 0 2>&1)"
RC_A=$?
printf '%s\n' "${OUT_A}" | grep -E 'test_noisy_' | sed 's/^/  /'
echo "  exit=${RC_A}"
echo

rows_of() {  # rows_of <output> <probe-name>
    printf '%s\n' "$1" | grep -E "test_noisy_$2" || true
}

matches() {  # matches <text> <extended-regex>
    printf '%s\n' "$1" | grep -cE "$2" || true
}

A_FLAKY="$(rows_of "${OUT_A}" flaky_probe)"
A_PASS="$(rows_of "${OUT_A}" pass_probe)"
A_ALWAYS="$(rows_of "${OUT_A}" always_probe)"
A_CRASH="$(rows_of "${OUT_A}" crash_probe)"

check "flaky row 1 -> NOISY(retry-pass)"      "1"  "$(matches "${A_FLAKY}" 'NOISY\(retry-pass\)')"
check "flaky rows 2-14 -> PASS"               "13" "$(matches "${A_FLAKY}" ' PASS$')"
check "pass probe -> PASS x14"                "14" "$(matches "${A_PASS}" ' PASS$')"
check "always probe -> NOISY(still-fail) x14" "14" "$(matches "${A_ALWAYS}" 'NOISY\(still-fail\)')"
check "crash probe -> NOISY(still-fail) x14"  "14" "$(matches "${A_CRASH}" 'NOISY\(still-fail\)')"
check "run fails overall (always+crash)"      "1"  "${RC_A}"

echo
echo "== B. control run without a manifest"
# Reset the flaky counter so row 1 fails again in the control run.
printf '0\n' > "$W/bin/flaky.counter"
OUT_B="$(AEAD_QEMU_EXPECT=/dev/null \
    ./scripts/qemu-matrix.sh --native-build "$W/bin" --arm-build /nonexistent \
    --backends soft,auto --only noisy --noisy-delay 0 2>&1)"
RC_B=$?
printf '%s\n' "${OUT_B}" | grep -E 'test_noisy_' | sed 's/^/  /'
echo "  exit=${RC_B}"
echo

check "no NOISY verdicts without a manifest"  "0"  "$(matches "${OUT_B}" 'NOISY\(')"
check "flaky row 1 is a plain FAIL(1)"        "1"  "$(matches "$(rows_of "${OUT_B}" flaky_probe)" 'FAIL')"

echo
if [ "${FAILURES}" -ne 0 ]; then
    echo "RESULT: FAIL (${FAILURES} assertion(s))"
    exit 1
fi
echo "RESULT: PASS -- NOISY(retry-pass) absorbs noise; still-fail/crash still fail"
exit 0

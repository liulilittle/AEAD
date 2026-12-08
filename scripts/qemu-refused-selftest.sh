#!/usr/bin/env bash
#
# Red/green proof for the REFUSED expectation type in scripts/qemu-matrix.sh.
#
# Builds three probe binaries outside the repository:
#   test_refuse_probe   exits non-zero with "AEAD_BACKEND_REFUSED" when a
#                       backend other than "soft" is forced   -> REFUSED(refused)
#   test_fallback_probe exits 0 and reports "[soft]" even when another backend
#                       is forced                            -> REFUSED(fallback)
#   test_silent_probe   ignores AEAD_FORCE_BACKEND and exits 0 without reporting
#                                                           -> FAIL(REFUSED unmet)
#
# Then runs the matrix twice:
#   A. with a manifest declaring REFUSED for all three -> exactly the first two
#      satisfy it; the run must FAIL only on test_silent_probe.
#   B. without any manifest -> all three are plain PASS/FAIL(3); proves the
#      REFUSED logic is what changes the verdict, not some other accident.
#
# The script asserts on the actual verdict lines, so a regression in the
# REFUSED implementation fails the selftest.
#
set -u
cd "$(cd "$(dirname "$0")/.." && pwd)" || exit 1

W=/tmp/refused-probe
rm -rf "$W"
mkdir -p "$W/bin"

HARNESS=build/wsl-release-native/tests/libaead_test_harness.a
[ -f "$HARNESS" ] || { echo "error: harness archive missing; run build-wsl.sh release native" >&2; exit 3; }

# --- probe 1: refuse -------------------------------------------------------
cat > "$W/refuse.c" <<'EOF'
#include "backend_log.h"
#include "runner.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

AEAD_TEST(refuse_non_soft)
{
    const char *forced = aead_test_forced_backend();

    if (forced != NULL && strcmp(forced, "soft") != 0) {
        printf("AEAD_BACKEND_REFUSED: backend '%s' unavailable on this CPU\n",
               forced);
        fflush(stdout);
        exit(3);
    }
    aead_backend_report("soft");
    AEAD_CHECK(1);
}
EOF

# --- probe 2: fall back ----------------------------------------------------
cat > "$W/fallback.c" <<'EOF'
#include "backend_log.h"
#include "runner.h"

AEAD_TEST(fallback_to_soft)
{
    /* A real dispatcher would check CPUID here; the probe always falls back. */
    aead_backend_report("soft");
    AEAD_CHECK(1);
}
EOF

# --- probe 3: silently ignore the forced backend ---------------------------
cat > "$W/silent.c" <<'EOF'
#include "backend_log.h"
#include "runner.h"

AEAD_TEST(silent_pass)
{
    AEAD_CHECK(1);
}
EOF

for p in refuse fallback silent; do
    gcc -O2 -std=c99 -I tests/harness -o "$W/bin/test_${p}_probe" "$W/${p}.c" \
        "$HARNESS" || exit 1
done

X86_ALL="qemu64,Nehalem,Westmere,Haswell,Skylake-Client,Skylake-Server,max"
cat > "$W/expect.txt" <<EOF
test_refuse_probe    ${X86_ALL}  REFUSED backend=aesni
test_fallback_probe  ${X86_ALL}  REFUSED backend=aesni
test_silent_probe    ${X86_ALL}  REFUSED backend=aesni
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

echo "== A. manifest declares REFUSED for all three probes"
OUT_A="$(AEAD_QEMU_EXPECT="$W/expect.txt" \
    ./scripts/qemu-matrix.sh --native-build "$W/bin" --arm-build /nonexistent \
    --backends aesni --only probe 2>&1)"
RC_A=$?
printf '%s\n' "${OUT_A}" | grep -E 'test_(refuse|fallback|silent)_probe' | sed 's/^/  /'
echo "  exit=${RC_A}"
echo

check "refuse probe -> REFUSED(refused) x7"  "7" "$(count_of "${OUT_A}" 'REFUSED(refused)')"
check "fallback probe -> REFUSED(fallback) x7" "7" "$(count_of "${OUT_A}" 'REFUSED(fallback)')"
check "silent probe -> FAIL(REFUSED unmet) x7" "7" "$(count_of "${OUT_A}" 'FAIL(REFUSED unmet)')"
check "run fails overall" "1" "${RC_A}"
check "summary counts refusals" "1" "$(count_of "${OUT_A}" 'expected refusals: 14')"

echo
echo "== B. control run without a manifest"
OUT_B="$(AEAD_QEMU_EXPECT=/dev/null \
    ./scripts/qemu-matrix.sh --native-build "$W/bin" --arm-build /nonexistent \
    --backends aesni --only probe 2>&1)"
RC_B=$?
printf '%s\n' "${OUT_B}" | grep -E 'test_(refuse|fallback|silent)_probe' | sed 's/^/  /'
echo "  exit=${RC_B}"
echo

check "no REFUSED verdicts without a manifest" "0" "$(count_of "${OUT_B}" 'REFUSED(')"
check "refuse probe is a plain FAIL(3) x7" "7" "$(count_of "${OUT_B}" 'FAIL(3)')"
check "fallback/silent probes are plain PASS x14" "14" "$(count_of "${OUT_B}" 'PASS')"

echo
if [ "${FAILURES}" -ne 0 ]; then
    echo "RESULT: FAIL (${FAILURES} assertion(s))"
    exit 1
fi
echo "RESULT: PASS -- REFUSED(refused|fallback) and FAIL(REFUSED unmet) all behave"
exit 0

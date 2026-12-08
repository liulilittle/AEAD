#!/usr/bin/env bash
# Red/green evidence for the step-3 backend gate in
# scripts/qemu-verify-backend.sh.
#
#  1. Default behaviour with the current library (no hook): must FAIL.
#  2. With --allow-missing-backend-report: must PASS with a loud exemption banner.
#  3. With a probe binary that DOES report "soft": must PASS without exemption.
#
# The probe is built outside the repository (in /tmp) and links the real
# harness, so it exercises exactly the same reporting channel the library will
# use once it calls aead_backend_report().
set -u
cd "$(cd "$(dirname "$0")/.." && pwd)" || exit 1

W=/tmp/backend-gate
rm -rf "$W"
mkdir -p "$W"

cat > "$W/probe.c" <<'EOF'
#include "backend_log.h"
#include "runner.h"

#include <string.h>

extern const char *aead_version_string(void);

AEAD_TEST(probe_reports_soft)
{
    /* Simulates the dispatcher: honour AEAD_FORCE_BACKEND, then report. */
    const char *forced = aead_test_forced_backend();
    const char *chosen = (forced != NULL) ? forced : "soft";

    aead_backend_report(chosen);
    AEAD_CHECK(aead_backend_last() != NULL);
    AEAD_CHECK(strcmp(aead_backend_last(), chosen) == 0);
    AEAD_CHECK(aead_version_string() != NULL);
}
EOF

HARNESS=build/wsl-release-native/tests/libaead_test_harness.a
LIB=build/wsl-release-native/libaead.a
[ -f "$HARNESS" ] || { echo "error: harness archive missing; run build-wsl.sh release native" >&2; exit 3; }

gcc -O2 -std=c99 -I tests/harness -o "$W/test_probe" "$W/probe.c" "$HARNESS" "$LIB" || exit 1

echo "### 1. default: no backend report -> gate must FAIL"
echo "\$ scripts/qemu-verify-backend.sh"
./scripts/qemu-verify-backend.sh
echo "exit=$?"
echo

echo "### 2. explicit waiver -> PASS with exemption banner"
echo "\$ scripts/qemu-verify-backend.sh --allow-missing-backend-report"
./scripts/qemu-verify-backend.sh --allow-missing-backend-report
echo "exit=$?"
echo

echo "### 3. probe binary that reports 'soft' -> gate must PASS (no waiver)"
echo "\$ scripts/qemu-verify-backend.sh --binary /tmp/backend-gate/test_probe --lib /nonexistent.a --log-dir /tmp/backend-gate/log"
./scripts/qemu-verify-backend.sh --binary "$W/test_probe" --lib /nonexistent.a \
    --log-dir "$W/log"
echo "exit=$?"

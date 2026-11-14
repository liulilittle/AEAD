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
cd /mnt/f/AEAD || exit 1

W=/tmp/refused-probe
rm -rf "$W"
mkdir -p "$W/bin"

HARNESS=build/wsl-release-native/tests/libaead_test_harness.a
[ -f "$HARNESS" ] || { echo "error: harness archive missing; run build-wsl.sh release native" >&2; exit 3; }

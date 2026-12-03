#!/bin/bash
# scripts/cross-arch-identity.sh -- prove the library produces identical bytes
# on every architecture it supports, including the portable-only fallback.
#
# Why this exists: each architecture has its own test suite and each suite checks
# against KAT vectors and/or OpenSSL.  That still permits one failure mode: if the
# *portable reference* itself differed per architecture (endianness, unaligned
# loads, a compile-time macro selecting a different path), every suite could pass
# locally while the library produced different bytes on different machines.  No
# single-architecture test can see that; interop would fail in the field.
#
# Method: build the same probe against each architecture's library, run it under
# that architecture's emulator, and compare the printed digests byte for byte.
# A digest of digests is printed per algorithm family, so a mismatch points at
# the family rather than at one huge blob.
#
# Usage: scripts/cross-arch-identity.sh [--log FILE]
# Exit: 0 all configurations agree, 1 a mismatch or a build failure.
set -u

ROOT_DIR="$(cd "$(dirname "$0")/.." && pwd)"
cd "$ROOT_DIR" || exit 1

LOG=""
if [ "${1:-}" = "--log" ] && [ -n "${2:-}" ]; then
    LOG="$2"
fi

PROBE="tests/cross_arch_identity/cross_arch_identity.c"
TMP=".opencode/tmp/crossarch"
mkdir -p "$TMP"

X86_LIB="build/wsl-release-native-shipped/libaead.a"
A64_LIB="build/wsl-release-aarch64/libaead.a"
A32_LIB="build/arm32/libaead.a"

for lib in "$X86_LIB" "$A64_LIB" "$A32_LIB"; do
    if [ ! -f "$lib" ]; then
        echo "MISSING LIBRARY: $lib"
        echo "  build it first (see docs/build.md); this script does not configure."
        exit 1
    fi
done

fail=0
run_case() {
    local label="$1" out="$2"
    shift 2
    if ! "$@" > "$out" 2>&1; then
        echo "RUN FAILED: $label"
        head -5 "$out"
        fail=$((fail+1))
        return
    fi
    if grep -qiE 'failed|error' "$out"; then
        echo "PROBE REPORTED AN ERROR: $label"
        grep -iE 'failed|error' "$out" | head -5
        fail=$((fail+1))
    fi
}

echo "=== building and running the identity probe on every configuration ==="

gcc -std=gnu99 -O2 -Iinclude "$PROBE" "$X86_LIB" -o "$TMP/probe_x86" 2>"$TMP/cc_x86.err" \
    || { echo "x86 build failed"; head -5 "$TMP/cc_x86.err"; exit 1; }
run_case "x86-64 native" "$TMP/out_x86.txt" "$TMP/probe_x86"

aarch64-linux-gnu-gcc -std=gnu99 -O2 -Iinclude "$PROBE" "$A64_LIB" \
    -o "$TMP/probe_a64" 2>"$TMP/cc_a64.err" \
    || { echo "aarch64 build failed"; head -5 "$TMP/cc_a64.err"; exit 1; }
run_case "aarch64 qemu max" "$TMP/out_a64.txt" \
    qemu-aarch64 -L /usr/aarch64-linux-gnu -cpu max "$TMP/probe_a64"

arm-linux-gnueabihf-gcc -std=gnu99 -O2 -static -march=armv7-a -mfpu=neon \
    -mfloat-abi=hard -Iinclude "$PROBE" "$A32_LIB" -o "$TMP/probe_a32" \
    2>"$TMP/cc_a32.err" \
    || { echo "armv7 build failed"; head -5 "$TMP/cc_a32.err"; exit 1; }
run_case "armv7 qemu max (crypto)" "$TMP/out_a32max.txt" \
    qemu-arm -L /usr/arm-linux-gnueabihf -cpu max "$TMP/probe_a32"
run_case "armv7 qemu cortex-a15 (portable)" "$TMP/out_a32a15.txt" \
    qemu-arm -L /usr/arm-linux-gnueabihf -cpu cortex-a15 "$TMP/probe_a32"

echo
echo "=== comparing every configuration against x86-64 ==="
for cfg in a64 a32max a32a15; do
    if diff -q "$TMP/out_x86.txt" "$TMP/out_$cfg.txt" > /dev/null 2>&1; then
        printf '  %-24s IDENTICAL\n' "$cfg"
    else
        printf '  %-24s DIFFERS\n' "$cfg"
        diff "$TMP/out_x86.txt" "$TMP/out_$cfg.txt" | head -20
        fail=$((fail+1))
    fi
done

# ---------------------------------------------------------------------------
# MSVC: a fourth compiler for the same architecture.
#
# The three qemu configurations above vary the ARCHITECTURE.  MSVC varies the
# COMPILER while keeping x86-64, and a compiler-specific miscompile (a different
# inline decision, a different constant-fold, a struct layout difference) would
# not appear in any of them.  This step is skipped with a clear message when the
# MSVC build has not been produced, because it is not available on every host.
# ---------------------------------------------------------------------------
MSVC_LIB="build/msvc-x64/aead.lib"
MSVC_OUT="$TMP/out_msvc.txt"
if [ -f "$MSVC_LIB" ]; then
    echo
    echo "=== building the probe with MSVC (same architecture, different compiler) ==="
    if command -v cmd.exe > /dev/null 2>&1; then
        # Capture the batch's own exit status.  Reading only "did it print digest
        # lines" conflated three different states: a probe that failed to compile
        # (build-msvc-probe.bat exits non-zero after echoing COMPILE FAILED), a
        # probe that ran and printed nothing, and a genuine mismatch.  The first
        # one was reported as SKIPPED while the gate still said RESULT: PASS, so a
        # broken MSVC comparison passed silently.
        bat_rc=0
        cmd.exe /c "tests\\cross_arch_identity\\build-msvc-probe.bat" > "$MSVC_OUT" 2>&1 || bat_rc=$?
        if [ "$bat_rc" -ne 0 ]; then
            printf '  %-24s FAILED (probe exited %s)\n' "msvc-x64" "$bat_rc"
            tr -d '\r' < "$MSVC_OUT" | grep -iE 'error|failed|not found|missing' | head -5
            fail=$((fail+1))
        else
            # The batch file echoes cl.exe progress; keep only the digest lines.
            # MSVC writes CRLF, so `$` would not match; strip the CR first and keep
            # only the "name <16 hex digits>" digest lines.
            tr -d '\r' < "$MSVC_OUT" \
                | grep -E '^[a-z_0-9]+ +[0-9a-f]{16}$' > "$TMP/out_msvc_clean.txt" \
                2>/dev/null || true
            if [ -s "$TMP/out_msvc_clean.txt" ]; then
                mv "$TMP/out_msvc_clean.txt" "$MSVC_OUT"
                if diff <(tr -d '\r' < "$TMP/out_x86.txt") <(tr -d '\r' < "$MSVC_OUT") \
                        > /dev/null 2>&1; then
                    printf '  %-24s IDENTICAL\n' "msvc-x64"
                else
                    printf '  %-24s DIFFERS\n' "msvc-x64"
                    diff <(tr -d '\r' < "$TMP/out_x86.txt") <(tr -d '\r' < "$MSVC_OUT") \
                        | head -20
                    fail=$((fail+1))
                fi
            else
                printf '  %-24s FAILED (probe exited 0 but printed no digests)\n' "msvc-x64"
                fail=$((fail+1))
            fi
        fi
    else
        echo "  msvc-x64                SKIPPED (cmd.exe not available)"
    fi
else
    echo
    echo "=== MSVC step skipped: $MSVC_LIB not built ==="
    echo "  (run scripts/build-msvc.ps1 first to include this comparison)"
fi

echo
echo "=== reference output (x86-64) ==="
cat "$TMP/out_x86.txt"

if [ "$fail" -eq 0 ]; then
    echo
    echo "RESULT: PASS"
else
    echo
    echo "RESULT: FAIL ($fail problem(s))"
fi

if [ -n "$LOG" ]; then
    cp "$TMP/out_x86.txt" "$LOG" 2>/dev/null || true
fi

[ "$fail" -eq 0 ]

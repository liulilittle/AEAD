#!/usr/bin/env bash
# SP340: direct A/B -- buggy vs fixed run_stage rc capture.
set -uo pipefail
echo "=== BUGGY (if cmd; then ... fi; rc=$?) ==="
buggy() {
    local name="$1"; shift
    if "$@"; then
        printf '  %s: OK\n' "$name"; return 0
    fi
    rc=$?
    printf '  %s: FAILED (rc=%d)\n' "$name" "$rc"
    exit "${rc}"
}
buggy "exit-7" sh -c 'exit 7'
echo "buggy final rc=$?"
echo
echo "=== FIXED (cmd; rc=$?; if rc) ==="
fixed() {
    local name="$1"; shift
    "$@"
    rc=$?
    if [ "${rc}" -eq 0 ]; then
        printf '  %s: OK\n' "$name"; return 0
    fi
    printf '  %s: FAILED (rc=%d)\n' "$name" "$rc"
    exit "${rc}"
}
fixed "exit-7" sh -c 'exit 7'
echo "fixed final rc=$?"


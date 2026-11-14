set -u
cd /mnt/f/AEAD || exit 1
run() {
    name="$1"; shift
    printf '=== %s\n' "$name"
    timeout 400 "$@" > "build/sp227-gate-$(echo "$name" | tr '/ ' '__').log" 2>&1
    rc=$?
    echo "   rc=$rc"
    tail -3 "build/sp227-gate-$(echo "$name" | tr '/ ' '__').log" | sed 's/^/   /'
}
run perf-floor-gate-selftest bash scripts/perf-floor-gate.sh --selftest
run qemu-cross-suite-selftest bash scripts/qemu-cross-suite.sh --selftest
run backend-gate-selftest bash scripts/backend-gate-selftest.sh
run qemu-refused-selftest bash scripts/qemu-refused-selftest.sh
run qemu-sigill-selftest bash scripts/qemu-sigill-selftest.sh


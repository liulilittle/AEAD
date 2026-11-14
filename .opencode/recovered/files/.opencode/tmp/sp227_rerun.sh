set -u
cd /mnt/f/AEAD || exit 1
run() {
    name="$1"; shift
    printf '=== %s\n' "$name"
    timeout 400 "$@" > "build/sp227b-$(echo "$name" | tr -c 'a-zA-Z0-9' '_').log" 2>&1
    rc=$?
    echo "   rc=$rc"
    tail -2 "build/sp227b-$(echo "$name" | tr -c 'a-zA-Z0-9' '_').log" | sed 's/^/   /'
}
run backend-gate-selftest bash scripts/backend-gate-selftest.sh
run qemu-refused-selftest bash scripts/qemu-refused-selftest.sh
run qemu-sigill-selftest bash scripts/qemu-sigill-selftest.sh
run check-missing bash scripts/check-missing.sh
run digest-ship-check bash scripts/digest-ship-check.sh


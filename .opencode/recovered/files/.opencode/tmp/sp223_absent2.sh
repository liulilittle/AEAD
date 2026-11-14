set -u
cd /mnt/f/AEAD || exit 1
BIN=build-deliver-riscv64/tests/digest/test_digest_dispatch
echo "== cpu WITHOUT zkn (real 'capability absent' axis)"
AEAD_GATE_TIER=riscv-zkn qemu-riscv64 -L /usr/riscv64-linux-gnu -cpu rv64 \
    "$BIN" --filter digest_gate_matches_cpu > .opencode/tmp/sp223-rv64-nozkn.out 2>&1
echo "rc=$?"
grep -E 'gate:|OK \]|FAIL|harness:' .opencode/tmp/sp223-rv64-nozkn.out | head -6

echo
echo "== cpu WITH zkn (control)"
AEAD_GATE_TIER=riscv-zkn qemu-riscv64 -L /usr/riscv64-linux-gnu \
    -cpu rv64,zksed=true,zkn=true,zknh=true \
    "$BIN" --filter digest_gate_matches_cpu > .opencode/tmp/sp223-rv64-zkn.out 2>&1
echo "rc=$?"
grep -E 'gate:|OK \]|FAIL|harness:' .opencode/tmp/sp223-rv64-zkn.out | head -6


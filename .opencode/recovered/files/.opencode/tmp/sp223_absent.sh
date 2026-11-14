set -u
cd /mnt/f/AEAD || exit 1
BIN=build-deliver-riscv64/tests/digest/test_digest_dispatch
echo "== host /proc/cpuinfo seen by qemu-user? (riscv build, cpu WITHOUT zkn)"
qemu-riscv64 -L /usr/riscv64-linux-gnu -cpu rv64 -e AEAD_GATE_TIER=riscv-zkn \
    "$BIN" --filter digest_gate_matches_cpu > .opencode/tmp/sp223-rv64-nozkn.out 2>&1
echo "rc=$?"
grep -E 'gate:|OK|FAIL|harness:' .opencode/tmp/sp223-rv64-nozkn.out | head -6

echo
echo "== same binary, cpu WITH zkn (control)"
qemu-riscv64 -L /usr/riscv64-linux-gnu \
    -cpu rv64,zksed=true,zkn=true,zknh=true -e AEAD_GATE_TIER=riscv-zkn \
    "$BIN" --filter digest_gate_matches_cpu > .opencode/tmp/sp223-rv64-zkn.out 2>&1
echo "rc=$?"
grep -E 'gate:|OK|FAIL|harness:' .opencode/tmp/sp223-rv64-zkn.out | head -6

echo
echo "== does qemu-user fake /proc/cpuinfo for riscv?"
qemu-riscv64 -L /usr/riscv64-linux-gnu -cpu rv64 /bin/cat /proc/cpuinfo 2>&1 | head -5


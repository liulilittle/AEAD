set -u
cd /mnt/f/AEAD || exit 1
bash .opencode/tmp/sp225_gate_capture.sh .opencode/tmp/sp225-gate-after.txt >/dev/null
echo "== diff before/after (x86 gate output):"
if diff -u .opencode/tmp/sp225-gate-before.txt .opencode/tmp/sp225-gate-after.txt; then
    echo "IDENTICAL"
fi
echo
echo "== test count on x86 (new KAT tiers must not appear here):"
( cd build-deliver && ctest -N | tail -1 )
echo
echo "== full ctest build-deliver:"
( cd build-deliver && timeout 500 ctest -j16 2>&1 | grep -E 'tests passed|^[[:space:]]+[0-9]+ - ' )


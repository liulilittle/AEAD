set -u
cd /mnt/f/AEAD || exit 1
echo "=== build build-rv-sha (0 objects -> full build)"
timeout 550 cmake --build build-rv-sha -j16 > .opencode/tmp/sp224-build-rv-sha.log 2>&1
rc=$?
echo "  build rc=$rc errors=$(grep -cE 'error:' .opencode/tmp/sp224-build-rv-sha.log)"
if [ "$rc" -eq 0 ]; then
    bash scripts/qemu-cross-suite.sh --build-dir build-rv-sha \
        --log build/sp224-build-rv-sha-suite.log 2>&1 | grep -E '^== |^RESULT|^  [a-z]'
fi
echo
echo "=== build-mut (native)"
timeout 550 cmake --build build-mut -j16 > .opencode/tmp/sp224-build-mut.log 2>&1
echo "  build rc=$? errors=$(grep -cE 'error:' .opencode/tmp/sp224-build-mut.log)"
( cd build-mut && timeout 400 ctest -j8 > /mnt/f/AEAD/.opencode/tmp/sp224-mut.log 2>&1 )
echo "  ctest rc=$?"
grep -E 'tests passed|^[[:space:]]+[0-9]+ - ' .opencode/tmp/sp224-mut.log | head -5


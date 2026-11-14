set -u
cd /mnt/f/AEAD || exit 1
echo "=== build-tls10 (native): ctest"
( cd build-tls10 && timeout 550 ctest -j8 > /mnt/f/AEAD/.opencode/tmp/sp224-tls10.log 2>&1 )
echo "  rc=$?"
grep -E 'tests passed|^[[:space:]]+[0-9]+ - ' .opencode/tmp/sp224-tls10.log | head -6
echo
echo "=== what does build-tls10 configure differently?"
grep -E '^AEAD_[A-Z_]+:BOOL=ON|^AEAD_[A-Z_]+:STRING' build-tls10/CMakeCache.txt \
    | grep -vE 'ARCH_X86_64|BUILD_TESTS|BUILD_BENCH|ENABLE_TEST' | sed 's/^/  /' | head -8


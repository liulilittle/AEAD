set -u
cd /mnt/f/AEAD || exit 1
echo "=== sources:"
sha256sum tests/x86/test_gcm_fused_spills.c bench/test_bench_basis.c \
          tests/pq/CMakeLists.txt CMakeLists.txt | cut -c1-16,66-
echo "=== build-deliver:"
( cd build-deliver && timeout 400 ctest -j16 2>&1 | grep -E 'tests passed' )
echo "=== build-ssl3-debug:"
( cd build-ssl3-debug && timeout 400 ctest -j16 2>&1 | grep -E 'tests passed' )
echo "=== build-c0-debug:"
( cd build-c0-debug && timeout 400 ctest -j16 2>&1 | grep -E 'tests passed' )


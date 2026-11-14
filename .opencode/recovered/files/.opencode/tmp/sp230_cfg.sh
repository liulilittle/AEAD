set -u
cd /mnt/f/AEAD || exit 1
for d in build-bench build-eddsa build-pq build-la-lasx build-irc-c0; do
    echo "=== $d"
    grep -E '^CMAKE_BUILD_TYPE:|^AEAD_BUILD_BENCH:|^AEAD_BUILD_TESTS:|^AEAD_ARCH_[A-Z0-9]+:BOOL=ON|^AEAD_SANITIZE' \
        "$d/CMakeCache.txt" 2>/dev/null | tr '\n' ' ' | sed 's/^/   /'
    echo
    printf '   tests: '
    ( cd "$d" && ctest -N 2>/dev/null | tail -1 )
    printf '   lasttest: '
    date -r "$d/Testing/Temporary/LastTest.log" '+%m-%d_%H:%M' 2>/dev/null || echo none
done


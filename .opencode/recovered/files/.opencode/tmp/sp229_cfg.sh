set -u
cd /mnt/f/AEAD || exit 1
for d in build-ssl3-debug build-ssl3-san build-c0-debug build/wsl-release-native; do
    echo "=== $d"
    grep -E '^CMAKE_BUILD_TYPE:|^AEAD_SANITIZE|^AEAD_STRICT|^CMAKE_C_FLAGS:' \
        "$d/CMakeCache.txt" 2>/dev/null | sed 's/^/   /'
    printf '   tests: '
    ( cd "$d" && ctest -N 2>/dev/null | tail -1 )
done


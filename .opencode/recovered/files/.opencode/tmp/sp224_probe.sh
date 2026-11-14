set -u
cd /mnt/f/AEAD || exit 1
for d in build-ssl3-aarch64 build-rv-sha build-sha-ppc64le build-sha-s390x build-tls10 build-mut; do
    echo "=== $d"
    [ -d "$d" ] || { echo "  ABSENT"; continue; }
    grep -E '^CMAKE_C_FLAGS:|^CMAKE_TOOLCHAIN_FILE|^CMAKE_CROSSCOMPILING_EMULATOR|^CMAKE_BUILD_TYPE:' \
        "$d/CMakeCache.txt" | sed 's/^/  /'
    printf '  tests: '; ( cd "$d" && ctest -N 2>/dev/null | tail -1 )
    printf '  sources: %s  built-objs: %s\n' \
        "$(find "$d" -name '*.o' -newer "$d/CMakeCache.txt" 2>/dev/null | wc -l)" \
        "$(find "$d" -name '*.o' 2>/dev/null | wc -l)"
done


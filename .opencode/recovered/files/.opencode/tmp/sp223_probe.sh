set -u
cd /mnt/f/AEAD || exit 1
for d in build-rv-rvv-nocpu build-rv-zkn-nocpu build-la-lasx-nohw; do
    echo "=== $d"
    [ -d "$d" ] || { echo "  ABSENT"; continue; }
    grep -E '^CMAKE_C_FLAGS:|^CMAKE_TOOLCHAIN_FILE|^CMAKE_CROSSCOMPILING_EMULATOR' "$d/CMakeCache.txt" \
        | sed 's/^/  /'
    grep -E '^AEAD_[A-Z_]+:BOOL=ON|^AEAD_[A-Z_]+:STRING' "$d/CMakeCache.txt" \
        | grep -vE 'ARCH_|BUILD_|ENABLE_TEST_HOOKS|TESTING' | sed 's/^/  /' | head -6
    echo "  tests registered: $(cd "$d" 2>/dev/null && ctest -N 2>/dev/null | tail -1)"
done


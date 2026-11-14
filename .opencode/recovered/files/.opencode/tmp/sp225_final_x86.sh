set -u
cd /mnt/f/AEAD || exit 1
echo "=== build-deliver full ctest (124 expected)"
( cd build-deliver && timeout 520 ctest -j16 2>&1 | grep -E 'tests passed|^[[:space:]]+[0-9]+ - ' )

echo
echo "=== clang tree: reconfigure (picks up CMakeLists change), build, ctest"
timeout 400 cmake -S . -B build/wsl-release-native-clang \
    > .opencode/tmp/sp225-reconf-clang.log 2>&1
echo "  cmake rc=$?"
timeout 400 cmake --build build/wsl-release-native-clang -j16 \
    >> .opencode/tmp/sp225-reconf-clang.log 2>&1
echo "  build rc=$? warn=$(grep -c 'warning:' .opencode/tmp/sp225-reconf-clang.log) err=$(grep -c ' error' .opencode/tmp/sp225-reconf-clang.log)"
( cd build/wsl-release-native-clang && timeout 400 ctest -j16 2>&1 | grep -E 'tests passed|^[[:space:]]+[0-9]+ - ' )


set -u
cd /mnt/f/AEAD || exit 1
for d in build-deliver build/wsl-release-native build-c0-debug build-ssl3-san; do
    echo "=== $d"
    ( cd "$d" && timeout 500 ctest -j16 2>&1 | grep -E 'tests passed|^[[:space:]]+[0-9]+ - ' | head -6 )
done


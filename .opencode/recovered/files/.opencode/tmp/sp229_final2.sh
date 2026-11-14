set -u
cd /mnt/f/AEAD || exit 1
for d in build-ssl3-debug build-c0-debug; do
    echo "=== $d"
    ( cd "$d" && timeout 500 ctest -j16 2>&1 | grep -E 'tests passed|^[[:space:]]+[0-9]+ - ' | head -5 )
done


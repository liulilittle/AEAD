set -u
cd /mnt/f/AEAD || exit 1
for d in build-sha-ppc64le build-sha-s390x build-rv-sha; do
    echo "=== $d"
    ( cd "$d" && timeout 520 ctest -j8 2>&1 | grep -E 'tests passed|^[[:space:]]+[0-9]+ - ' )
done


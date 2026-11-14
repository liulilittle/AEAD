set -u
cd /mnt/f/AEAD || exit 1
for d in build-ssl3-debug; do
    echo "=== $d"
    timeout 500 cmake --build "$d" -j16 > ".opencode/tmp/sp229-build-$d.log" 2>&1
    echo "   build rc=$? err=$(grep -c ' error' ".opencode/tmp/sp229-build-$d.log") warn=$(grep -c 'warning:' ".opencode/tmp/sp229-build-$d.log")"
    ( cd "$d" && timeout 400 ctest -j16 2>&1 | grep -E 'tests passed|^[[:space:]]+[0-9]+ - ' | head -8 )
done


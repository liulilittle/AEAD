set -u
cd /mnt/f/AEAD || exit 1
for d in build-bench build-eddsa build-pq build-la-lasx build-irc-c0; do
    echo "=== $d"
    timeout 400 cmake --build "$d" -j16 > ".opencode/tmp/sp230-b-$d.log" 2>&1
    rc=$?
    printf '   build rc=%s err=%s warn=%s\n' "$rc" \
        "$(grep -cE 'error:' ".opencode/tmp/sp230-b-$d.log")" \
        "$(grep -c 'warning:' ".opencode/tmp/sp230-b-$d.log")"
    if [ "$rc" -ne 0 ]; then
        grep -m3 -E 'error:' ".opencode/tmp/sp230-b-$d.log" | sed 's/^/     /'
        continue
    fi
    n=$( cd "$d" && ctest -N 2>/dev/null | tail -1 )
    echo "   $n"
    if [ "${n#Total Tests: }" != "0" ]; then
        ( cd "$d" && timeout 400 ctest -j8 2>&1 | grep -E 'tests passed|^[[:space:]]+[0-9]+ - ' | head -5 )
    fi
done


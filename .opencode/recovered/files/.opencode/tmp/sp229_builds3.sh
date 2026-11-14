set -u
cd /mnt/f/AEAD || exit 1
for d in build-deliver build-ssl3-san build-c0-debug build/wsl-release-native; do
    echo "=== $d"
    timeout 500 cmake --build "$d" -j16 > ".opencode/tmp/sp229-b3-$d.log" 2>&1
    rc=$?
    printf '   build rc=%s err=%s warn=%s\n' "$rc" \
        "$(grep -cE 'error:' ".opencode/tmp/sp229-b3-$d.log")" \
        "$(grep -c 'warning:' ".opencode/tmp/sp229-b3-$d.log")"
    if [ "$rc" -ne 0 ]; then
        grep -m3 -E 'error:' ".opencode/tmp/sp229-b3-$d.log" | sed 's/^/     /'
    fi
done


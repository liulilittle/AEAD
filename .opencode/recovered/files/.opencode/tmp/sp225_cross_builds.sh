set -u
cd /mnt/f/AEAD || exit 1
for d in build-deliver-aarch64 build-deliver-arm32 build-deliver-mips64 \
         build-deliver-loongarch64 build-deliver-s390x; do
    timeout 400 cmake -S . -B "$d" > ".opencode/tmp/sp225-reconf-$d.log" 2>&1
    timeout 400 cmake --build "$d" -j16 >> ".opencode/tmp/sp225-reconf-$d.log" 2>&1
    rc=$?
    printf '%-28s build rc=%s warn=%s err=%s\n' "$d" "$rc" \
        "$(grep -c 'warning:' ".opencode/tmp/sp225-reconf-$d.log")" \
        "$(grep -c ' error' ".opencode/tmp/sp225-reconf-$d.log")"
    if [ "$rc" -ne 0 ]; then
        grep -m3 -E ' error|warning:' ".opencode/tmp/sp225-reconf-$d.log" | sed 's/^/    /'
    fi
done


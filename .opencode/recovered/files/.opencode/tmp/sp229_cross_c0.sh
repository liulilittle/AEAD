set -u
cd /mnt/f/AEAD || exit 1
for d in build-deliver-aarch64 build-deliver-arm32 build-deliver-riscv64 \
         build-deliver-ppc64le build-deliver-s390x build-deliver-mips64 \
         build-deliver-loongarch64; do
    timeout 400 cmake --build "$d" -j16 > ".opencode/tmp/sp229-x-$d.log" 2>&1
    rc=$?
    printf '%-28s rc=%s err=%s warn=%s\n' "$d" "$rc" \
        "$(grep -cE 'error:' ".opencode/tmp/sp229-x-$d.log")" \
        "$(grep -c 'warning:' ".opencode/tmp/sp229-x-$d.log")"
    if [ "$rc" -ne 0 ]; then
        grep -m3 -E 'error:' ".opencode/tmp/sp229-x-$d.log" | sed 's/^/     /'
    fi
done


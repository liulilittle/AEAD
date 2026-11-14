set -u
cd /mnt/f/AEAD || exit 1
for d in build-deliver-aarch64 build-deliver-arm32 build-deliver-mips64 \
         build-deliver-loongarch64; do
    echo "=== $d serial rerun (one tree at a time)"
    ( cd "$d" && timeout 560 ctest --rerun-failed -j1 \
        > "/mnt/f/AEAD/build/sp225-$d-serial.log" 2>&1 )
    echo "  rc=$?"
    grep -E 'tests passed' "build/sp225-$d-serial.log" | tail -1
done


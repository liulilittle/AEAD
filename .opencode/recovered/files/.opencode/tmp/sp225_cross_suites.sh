set -u
cd /mnt/f/AEAD || exit 1
for d in build-deliver-aarch64 build-deliver-arm32 build-deliver-mips64 \
         build-deliver-loongarch64; do
    bash scripts/qemu-cross-suite.sh --build-dir "$d" \
        --log "build/sp225-$d-suite.log" > "build/sp225-$d-suite.out" 2>&1
    printf '%-28s ' "$d"
    grep -E '^RESULT' "build/sp225-$d-suite.out" || echo "NO RESULT LINE"
done


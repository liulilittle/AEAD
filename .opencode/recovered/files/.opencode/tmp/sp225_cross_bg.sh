set -u
cd /mnt/f/AEAD || exit 1
for d in build-deliver-aarch64 build-deliver-arm32 build-deliver-mips64 \
         build-deliver-loongarch64; do
    nohup bash scripts/qemu-cross-suite.sh --build-dir "$d" \
        --log "build/sp225-$d-suite.log" \
        > "build/sp225-$d-suite.out" 2>&1 &
    echo "started $d pid=$!"
done
sleep 3
echo done


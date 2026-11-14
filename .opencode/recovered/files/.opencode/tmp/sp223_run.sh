set -u
cd /mnt/f/AEAD || exit 1
for d in build-rv-rvv-nocpu build-rv-zkn-nocpu build-la-lasx-nohw; do
    echo "=== $d"
    bash scripts/qemu-cross-suite.sh --build-dir "$d" \
        --log "build/sp223-$d.log" 2>&1 | grep -E '^== |^RESULT|^  [a-z]'
    echo "  rc=${PIPESTATUS[0]}"
done


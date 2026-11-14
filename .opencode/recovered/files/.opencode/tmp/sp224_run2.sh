set -u
cd /mnt/f/AEAD || exit 1
for d in build-ssl3-aarch64 build-tls10; do
    echo "=== build $d"
    timeout 550 cmake --build "$d" -j16 > ".opencode/tmp/sp224-build-$d.log" 2>&1
    rc=$?
    echo "  build rc=$rc errors=$(grep -cE 'error:' ".opencode/tmp/sp224-build-$d.log")"
    [ "$rc" -eq 0 ] || { grep -m3 'error:' ".opencode/tmp/sp224-build-$d.log" | sed 's/^/  /'; continue; }
    bash scripts/qemu-cross-suite.sh --build-dir "$d" --log "build/sp224-$d.log" 2>&1 \
        | grep -E '^== |^RESULT|^  [a-z]'
done


set -u
cd /mnt/f/AEAD || exit 1
BIN=build-deliver-loongarch64/tests/sp4/test_sp4_kat
for cpu in la132 la464 max; do
    echo "== -cpu $cpu"
    qemu-loongarch64 -L /usr/loongarch64-linux-gnu -cpu "$cpu" "$BIN" \
        > ".opencode/tmp/sp223-la-$cpu.out" 2>&1
    echo "  rc=$?"
    grep -m2 -E 'sp9_credit chacha20_xor|harness: [0-9]+ run|SIGILL|illegal' \
        ".opencode/tmp/sp223-la-$cpu.out" | sed 's/^/  /'
done


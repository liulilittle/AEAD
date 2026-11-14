set -u
cd /mnt/f/AEAD || exit 1
for d in aarch64 arm32 mips64 loongarch64; do
    printf '%-14s ' "$d"
    if [ -f "build/sp225-build-deliver-$d-suite.out" ]; then
        grep -E '^RESULT' "build/sp225-build-deliver-$d-suite.out" || echo "(running)"
    else
        echo "(no log)"
    fi
done
echo "--- still alive:"
pgrep -af 'qemu-cross-suite' | wc -l


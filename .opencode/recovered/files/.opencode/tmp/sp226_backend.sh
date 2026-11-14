set -u
cd /mnt/f/AEAD || exit 1
for d in build-deliver build-deliver-aarch64 build-deliver-arm32 \
         build-deliver-riscv64 build-deliver-ppc64le \
         build-deliver-s390x build-deliver-mips64 build-deliver-loongarch64; do
    printf '%-28s ' "$d"
    out=$( cd "$d" && timeout 300 ctest -V -R '^aead_backend_parity$' 2>&1 )
    printf '%s\n' "$out" | grep -iE 'backend|gate|->' | head -2 | sed 's/^[0-9]*: //' | tr '\n' '|'
    printf '%s\n' "$out" | grep -E 'Passed|Failed' | head -1 | sed 's/^[0-9]*: //' | tr -d '\n'
    echo
done


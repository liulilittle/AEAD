set -u
cd /mnt/f/AEAD || exit 1
for d in build-deliver-arm32 build-deliver-riscv64 build-deliver-ppc64le \
         build-deliver-mips64 build-deliver-aarch64 build-deliver-s390x \
         build-sve2 build-rv-rvv-nocpu build-rv-zkn-nocpu build-la-lasx-nohw; do
    [ -d "$d" ] || continue
    printf '%-30s ' "$d"
    out=$( cd "$d" && timeout 200 ctest -R perf_floor_headroom 2>&1 )
    echo "$(printf '%s' "$out" | grep -oE '[0-9]+% tests passed[^.]*|RESULT: (PASS|FAIL|SKIP)[^-]*' | head -1)"
done


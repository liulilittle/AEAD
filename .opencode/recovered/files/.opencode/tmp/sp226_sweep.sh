set -u
cd /mnt/f/AEAD || exit 1
for d in build-deliver-aarch64 build-deliver-riscv64 build-deliver-ppc64le \
         build-deliver-s390x build-deliver-mips64 build-deliver-loongarch64 \
         build-deliver-arm32 build-sve2 build-rv-zkn-nocpu build-la-lasx-nohw \
         build/wsl-release-native-clang; do
    printf '%-32s ' "$d"
    ( cd "$d" && timeout 200 ctest -R perf_floor_headroom 2>&1 \
        | grep -oE '[0-9]+% tests passed' | head -1 )
done


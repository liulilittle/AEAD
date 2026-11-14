set -u
cd /mnt/f/AEAD || exit 1
OUT=.opencode/tmp
for arch in aarch64 s390x ppc64le mips64 loongarch64 riscv64; do
  bd=build-deliver-$arch
  echo "=== $arch start $(date +%H:%M:%S)"
  ( cd "$bd" && ctest -j8 --output-on-failure ) \
      > "$OUT/sp218-full-$arch.log" 2>&1
  echo "=== $arch rc=$? $(date +%H:%M:%S)"
  grep -E 'tests passed|tests failed' "$OUT/sp218-full-$arch.log" | tail -2
done
echo "ALL DONE $(date +%H:%M:%S)"


#!/usr/bin/env bash
# SP237: re-execute every PARTIAL tree in full so its LastTest.log records the
# whole suite again.  The cross trees already carry their emulator in
# CMAKE_CROSSCOMPILING_EMULATOR (CMakeCache.txt), so plain ctest works.
set -u
cd /mnt/f/AEAD || exit 1
LOG=build/sp237-rerun.log
: > "$LOG"

trees=(
  build-c0-san
  build-deliver-aarch64
  build-deliver-arm32
  build-deliver-loongarch64
  build-deliver-mips64
  build-deliver-ppc64le
  build-deliver-riscv64
  build-deliver-s390x
  build-la-lasx-nohw
  build-rv-rvv-nocpu
  build-rv-sha
  build-rv-zkn-nocpu
  build-sha-ppc64le
  build-sha-s390x
  build-ssl3-aarch64
  build-sve2
)

for tree in "${trees[@]}"; do
  if [ ! -d "$tree" ]; then
    echo "$tree MISSING-DIR" >> "$LOG"
    continue
  fi
  echo "########## $tree" >> "$LOG"
  ( cd "$tree" && timeout 2400 ctest -j4 --output-on-failure \
      >> /mnt/f/AEAD/build/sp237-rerun.log 2>&1 )
  echo "  EXIT=$?" >> "$LOG"
done
echo "########## ALL-DONE" >> "$LOG"


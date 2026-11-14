set -u
cd /mnt/f/AEAD || exit 1
for a in ppc64le loongarch64 mips64 aarch64; do
  echo "== $a cpu/emulator"
  grep -m1 'CROSSCOMPILING_EMULATOR' -A2 "cmake/toolchain-${a}-linux-gnu.cmake" \
      2>/dev/null | tr '\n' ' '
  echo
  ( cd "build-deliver-$a" && ctest -V -R "'^soft_aes\$'" 2>&1 \
      | sed -n 's/.*Test command: //p' | head -1 )
done


set -u
cd /mnt/f/AEAD || exit 1
for arch in s390x aarch64; do
  case "$arch" in
    s390x) trio=s390x-linux-gnu ;;
    aarch64) trio=aarch64-linux-gnu ;;
  esac
  bd=build-deliver-$arch
  echo "=== $arch reconfigure"
  cmake -S . -B "$bd" \
    -DCMAKE_CROSSCOMPILING_EMULATOR="qemu-$arch;-L;/usr/$trio" \
    > ".opencode/tmp/sp218-cfg-$arch.log" 2>&1
  echo "cfg rc=$?"
  echo "=== $arch ctest subset"
  ( cd "$bd" && ctest -j8 -R 'digest|soft|api' \
      --output-on-failure > "/mnt/f/AEAD/.opencode/tmp/sp218-ctest-$arch.log" 2>&1 )
  echo "ctest rc=$?"
  grep -E 'tests passed|tests failed|Failed' \
      "/mnt/f/AEAD/.opencode/tmp/sp218-ctest-$arch.log" | tail -5
done


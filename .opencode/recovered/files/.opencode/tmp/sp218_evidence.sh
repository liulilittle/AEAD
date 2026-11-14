set -u
cd /mnt/f/AEAD || exit 1
run() {
  arch="$1"; trio="$2"; shift 2
  echo "===== $arch"
  ( cd "build-deliver-$arch" && ctest -V -R "$1" 2>&1 ) \
    | grep -E 'roundtrip:|skip |FAIL|harness:' | head -12
}
run ppc64le powerpc64le-linux-gnu 'digest_gate_ppc-sha'
run riscv64 riscv64-linux-gnu 'digest_gate_riscv-zkn$'
run s390x s390x-linux-gnu 'digest_gate_s390x-kimd$'
run mips64 mips64-linux-gnuabi64 'sp4_kat'
run loongarch64 loongarch64-linux-gnu 'sp4_kat'


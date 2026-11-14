set -u
cd /mnt/f/AEAD || exit 1
line() {
  arch="$1"; pat="$2"
  printf '%-12s ' "$arch"
  ( cd "build-deliver-$arch" && ctest -V -R "$pat" 2>&1 ) \
    | grep -m1 '^[0-9]*: gate: ' | sed 's/^[0-9]*: //'
}
line ppc64le 'digest_gate_ppc-sha'
line riscv64 'digest_gate_riscv-zkn$'
line riscv64 'digest_gate_riscv-zkn-sha512'
line s390x 'digest_gate_s390x-kimd$'
line s390x 'digest_gate_s390x-kimd-sha512'
line aarch64 'digest_gate_shani'
line aarch64 'digest_gate_avx2'


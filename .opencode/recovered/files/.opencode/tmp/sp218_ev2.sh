set -u
cd /mnt/f/AEAD || exit 1
show() {
  arch="$1"; pat="$2"
  echo "===== $arch  $pat"
  ( cd "build-deliver-$arch" && ctest -V -R "$pat" 2>&1 ) \
    | sed -n '/Test command:/p;/\[ RUN/p;/\[  *OK/p;/skip /p;/FAIL/p;/dispatch\|selected\|backend /p' \
    | head -20
}
show ppc64le 'digest_gate_ppc-sha'
show riscv64 'digest_gate_riscv-zkn$'


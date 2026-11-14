set -u
cd /mnt/f/AEAD || exit 1
show() {
    arch="$1"; tree="$2"; pat="$3"
    printf '%-22s %-18s ' "$tree" "$pat"
    out=$( cd "$tree" && timeout 200 ctest -V -R "$pat" 2>&1 )
    line=$(printf '%s\n' "$out" | grep -m1 'gate: ' | sed 's/^[0-9]*: //')
    [ -n "$line" ] && echo "$line" || printf '%s\n' "$out" | grep -m1 'harness: [0-9]* run' | sed 's/^[0-9]*: //'
}
echo "--- zkn gate: hardware visible vs hidden"
show riscv64        build-deliver-riscv64  'digest_gate_riscv-zkn$'
show riscv64-nocpu  build-rv-zkn-nocpu     'digest_gate_riscv-zkn$'
echo
echo "--- zkn sha512"
show riscv64        build-deliver-riscv64  'digest_gate_riscv-zkn-sha512'
show riscv64-nocpu  build-rv-zkn-nocpu     'digest_gate_riscv-zkn-sha512'
echo
echo "--- which macro each source consults"
grep -rn 'AEAD_ZKN_NO_CPUINFO\|AEAD_RVV_NO_CPUINFO\|AEAD_LASX_NO_HWCAP' src/ | head -8


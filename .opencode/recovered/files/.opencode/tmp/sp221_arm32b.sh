set -u
cd /mnt/f/AEAD || exit 1
show() {
    arch="$1"; pat="$2"
    printf '%-14s %-22s ' "$arch" "$pat"
    out=$( cd "build-deliver-$arch" && timeout 200 ctest -V -R "$pat" 2>&1 )
    line=$(printf '%s\n' "$out" | grep -m1 'gate: ' | sed 's/^[0-9]*: //')
    if [ -n "$line" ]; then
        echo "$line"
    else
        printf '%s\n' "$out" | grep -m1 -E 'harness: [0-9]+ run' | sed 's/^[0-9]*: //'
    fi
}
show arm32 'digest_gate_shani'
show arm32 'digest_gate_avx2'
show arm32 'sp4_kat'
show arm32 'aead_backend_parity'
show arm32 'sha256|digest_kat'


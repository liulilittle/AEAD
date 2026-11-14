set -u
cd /mnt/f/AEAD || exit 1
line() {
    tree="$1"; pat="$2"
    printf '%-22s %-24s ' "${tree#build-}" "$pat"
    out=$( cd "$tree" && timeout 200 ctest -V -R "$pat" 2>&1 )
    l=$(printf '%s\n' "$out" | grep -m1 'gate: ' | sed 's/^[0-9]*: //')
    [ -n "$l" ] && echo "$l" || printf '%s\n' "$out" \
        | grep -m1 'harness: [0-9]* run' | sed 's/^[0-9]*: //'
}
line build-sha-ppc64le 'digest_gate_ppc-sha'
line build-deliver-ppc64le 'digest_gate_ppc-sha'
line build-sha-s390x 'digest_gate_s390x-kimd$'
line build-sha-s390x 'digest_gate_s390x-kimd-sha512'
line build-deliver-s390x 'digest_gate_s390x-kimd-sha512'


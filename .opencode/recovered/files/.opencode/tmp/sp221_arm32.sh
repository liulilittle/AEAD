set -u
cd /mnt/f/AEAD || exit 1
for pat in 'digest_gate_shani' 'digest_gate_avx2' 'sp4_kat' 'aead_backend_parity'; do
    printf '%-22s ' "$pat"
    ( cd build-deliver-arm32 && timeout 200 ctest -V -R "$pat" 2>&1 ) \
        | grep -m1 -E '^[0-9]*: gate: |harness:' | sed 's/^[0-9]*: //'
done


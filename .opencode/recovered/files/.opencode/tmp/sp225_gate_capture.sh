set -u
cd /mnt/f/AEAD || exit 1
out="${1:-.opencode/tmp/sp225-gate-before.txt}"
: > "$out"
for t in shani avx2 avx512 bmi md5-avx2 blake2-avx2 ppc-sha \
         s390x-kimd s390x-kimd-sha512 riscv-zkn riscv-zkn-sha512; do
    printf '%s ' "$t" >> "$out"
    ( cd build-deliver && ctest -V -R "^digest_gate_${t}\$" 2>&1 \
        | grep -E 'gate: |Passed|Failed' | sed 's/^[0-9]*: //' | tr '\n' '|' ) >> "$out"
    echo >> "$out"
done
cat "$out"


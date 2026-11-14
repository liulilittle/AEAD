set -u
cd /mnt/f/AEAD/build-ssl3-san || exit 1
out=/mnt/f/AEAD/build/sp229-ssl3-san-individual2.log
: > "$out"
for t in isa_dead_kernel_gate doc_snippets isa_compile_flags constant_time \
         aead_ccm aead_openssl_diff bench_modes_legs; do
    printf '%-22s ' "$t" >> "$out"
    timeout 560 ctest -R "^${t}$" >> "$out" 2>&1
    printf 'rc=%s\n' "$?" >> "$out"
done
echo "DONE" >> "$out"


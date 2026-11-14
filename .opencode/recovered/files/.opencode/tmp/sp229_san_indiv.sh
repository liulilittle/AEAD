set -u
cd /mnt/f/AEAD/build-ssl3-san || exit 1
out=/mnt/f/AEAD/build/sp229-ssl3-san-individual.log
: > "$out"
for t in isa_dead_kernel_gate doc_snippets text_encoding perf_floor_selftest \
         soft_sm4 pq_mlkem pq_simd isa_compile_flags; do
    printf '%-24s ' "$t" >> "$out"
    timeout 520 ctest -R "^${t}$" >> "$out" 2>&1
    rc=$?
    printf 'rc=%s\n' "$rc" >> "$out"
done
echo "DONE" >> "$out"


set -u
cd /mnt/f/AEAD/build-c0-san || exit 1
for t in pq_slhdsa tls_asio tls13_enhance; do
    printf '%-24s ' "$t"
    out=$(timeout 420 ctest -R "^${t}\$" 2>&1)
    echo "$(printf '%s' "$out" | grep -oE '[0-9]+% tests passed[^,]*, [0-9]+ tests failed out of [0-9]+' | head -1) rc=$?"
done


set -u
cd /mnt/f/AEAD/build-c0-san || exit 1
for t in doc_snippets constant_time aead_gcm_siv aead_backend_parity aead_irc_simd; do
    printf '%-24s ' "$t"
    out=$(timeout 300 ctest -R "^${t}\$" 2>&1)
    echo "$(printf '%s' "$out" | grep -oE '[0-9]+% tests passed[^,]*, [0-9]+ tests failed out of [0-9]+' | head -1)"
done


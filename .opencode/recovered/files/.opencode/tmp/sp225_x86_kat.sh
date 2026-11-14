set -u
cd /mnt/f/AEAD || exit 1
echo "== reconfigure + build build-deliver"
timeout 400 cmake -S . -B build-deliver > .opencode/tmp/sp225-reconf.log 2>&1
echo "  cmake rc=$?"
timeout 400 cmake --build build-deliver -j16 >> .opencode/tmp/sp225-reconf.log 2>&1
echo "  build rc=$? warn=$(grep -c 'warning:' .opencode/tmp/sp225-reconf.log) err=$(grep -c ' error' .opencode/tmp/sp225-reconf.log)"
( cd build-deliver && ctest -N | tail -1 )
for t in digest_kat_avx512 digest_kat_blake2-avx2 digest_kat_md5-avx2; do
    printf '  %-24s ' "$t"
    ( cd build-deliver && ctest -V -R "^${t}\$" 2>&1 \
        | grep -E 'kat_backend: |Passed|Failed' | sed 's/^[0-9]*: //' | tr '\n' '|' )
    echo
done


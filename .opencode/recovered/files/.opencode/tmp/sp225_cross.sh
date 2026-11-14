set -u
cd /mnt/f/AEAD || exit 1
for d in build-sha-ppc64le build-sha-s390x build-rv-sha; do
    echo "=== $d"
    timeout 520 cmake --build "$d" -j16 > ".opencode/tmp/sp225-build-$d.log" 2>&1
    rc=$?
    echo "  build rc=$rc warnings=$(grep -c 'warning:' ".opencode/tmp/sp225-build-$d.log") errors=$(grep -c ' error' ".opencode/tmp/sp225-build-$d.log")"
    [ "$rc" -eq 0 ] || { grep -m4 -E ' error|warning:' ".opencode/tmp/sp225-build-$d.log" | sed 's/^/  /'; continue; }
    ( cd "$d" && ctest -N | grep -E 'digest_kat_(ppc-sha|s390x-kimd|riscv-zkn)' | sed 's/^/  registered: /' )
    for t in $(cd "$d" && ctest -N | grep -oE 'digest_kat_(ppc-sha|s390x-kimd-sha512|s390x-kimd|riscv-zkn-sha512|riscv-zkn)$'); do
        printf '  %-26s ' "$t"
        ( cd "$d" && ctest -V -R "^${t}\$" 2>&1 | grep -E 'kat_backend: |Passed|Failed' | sed 's/^[0-9]*: //' | tr '\n' '|' )
        echo
    done
done


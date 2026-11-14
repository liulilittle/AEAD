set -u
cd /mnt/f/AEAD || exit 1
for d in build-ssl3-san build-c0-san; do
    echo "=== $d"
    timeout 400 cmake -S . -B "$d" > ".opencode/tmp/sp229-reconf2-$d.log" 2>&1
    timeout 400 cmake --build "$d" -j16 >> ".opencode/tmp/sp229-reconf2-$d.log" 2>&1
    printf '   build err=%s warn=%s  ' \
        "$(grep -cE 'error:' ".opencode/tmp/sp229-reconf2-$d.log")" \
        "$(grep -c 'warning:' ".opencode/tmp/sp229-reconf2-$d.log")"
    grep -o 'pq_slhdsa PROPERTIES.*TIMEOUT "[0-9]*"' "$d/tests/pq/CTestTestfile.cmake" \
        | grep -o 'TIMEOUT "[0-9]*"'
done


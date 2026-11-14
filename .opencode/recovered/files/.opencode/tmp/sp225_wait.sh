set -u
cd /mnt/f/AEAD || exit 1
for i in $(seq 1 20); do
    n=$(pgrep -c -f "ctest -j12" || true)
    [ "${n:-0}" -eq 0 ] && break
    sleep 30
done
for f in build/sp225-s390x-suite.log build/sp225-rv-sha-suite.log; do
    echo "== $f"
    grep -E 'tests passed' "$f" | tail -1
    echo "   SIGHUP: $(grep -c 'SIGHUP' "$f")  Failed: $(grep -c 'Failed  ' "$f")"
done


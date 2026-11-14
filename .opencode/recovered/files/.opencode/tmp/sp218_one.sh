set -u
cd /mnt/f/AEAD || exit 1
arch="$1"
bd="build-deliver-$arch"
[ -d "$bd" ] || { echo "missing $bd"; exit 3; }
start=$(date +%s)
( cd "$bd" && timeout 520 ctest -j8 -E 'pq_slhdsa' --output-on-failure ) \
    > ".opencode/tmp/sp218-run-$arch.log" 2>&1
rc=$?
end=$(date +%s)
echo "arch=$arch rc=$rc elapsed=$((end-start))s"
grep -E 'tests passed|tests failed' ".opencode/tmp/sp218-run-$arch.log" | tail -2
grep -E '^\s+[0-9]+ - ' ".opencode/tmp/sp218-run-$arch.log" | head -15


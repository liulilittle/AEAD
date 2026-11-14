set -u
cd /mnt/f/AEAD || exit 1
for d in build-rv-rvv-nocpu build-rv-zkn-nocpu build-la-lasx-nohw; do
    echo "=== build $d"
    timeout 500 cmake --build "$d" -j16 > ".opencode/tmp/sp223-build-$d.log" 2>&1
    echo "  build rc=$?  errors=$(grep -cE 'error:' ".opencode/tmp/sp223-build-$d.log")"
done


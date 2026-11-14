set -u
cd /mnt/f/AEAD || exit 1
for d in build-la-lasx-nohw build-deliver-loongarch64; do
    timeout 400 cmake --build "$d" -j16 > ".opencode/tmp/sp223-rebuild-$d.log" 2>&1
    rc=$?
    errs=$(grep -cE 'error:|warning:' ".opencode/tmp/sp223-rebuild-$d.log")
    echo "$d rc=$rc err=$errs"
done
echo "--- re-run the LASX sp4 KAT (comment change must not alter behaviour)"
( cd build-la-lasx-nohw && ctest -R '^sp4_kat$' 2>&1 | grep -E 'tests passed' )
( cd build-deliver-loongarch64 && ctest -R '^sp4_kat$' 2>&1 | grep -E 'tests passed' )


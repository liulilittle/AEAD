set -u
cd /mnt/f/AEAD || exit 1
echo "== LASX no-hwcap variant: sp9_credit lines"
( cd build-la-lasx-nohw && ctest -V -R '^sp4_kat$' 2>&1 ) \
    | grep -E 'sp9_credit|harness:' | sed 's/^[0-9]*: //' | head -10
echo
echo "== RVV nocpu variant"
( cd build-rv-rvv-nocpu && ctest -V -R '^sp4_kat$' 2>&1 ) \
    | grep -E 'sp9_credit|harness:' | sed 's/^[0-9]*: //' | head -10
echo
echo "== RISC-V Zkn nocpu variant"
( cd build-rv-zkn-nocpu && ctest -V -R '^sp4_kat$' 2>&1 ) \
    | grep -E 'sp9_credit|harness:' | sed 's/^[0-9]*: //' | head -10


set -u
cd /mnt/f/AEAD || exit 1
grep -E '^ *[0-9]+ - ' build/sp229-ssl3-san.log | sed 's/^/   /'
echo "=== serial rerun of the failed set"
( cd build-ssl3-san && timeout 560 ctest --rerun-failed -j1 \
    > /mnt/f/AEAD/build/sp229-ssl3-san-serial.log 2>&1 )
echo "   rc=$?"
grep -E 'tests passed|^[[:space:]]+[0-9]+ - ' build/sp229-ssl3-san-serial.log | head -6


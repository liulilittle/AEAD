set -u
cd /mnt/f/AEAD || exit 1
for i in 1 2 3 4 5 6 7 8; do
    n=$(pgrep -c -f 'ctest -j8' || true)
    if [ "${n:-0}" -eq 0 ]; then
        break
    fi
    sleep 45
done
echo "=== summary:"
grep -E 'tests passed|^[[:space:]]+[0-9]+ - ' build/sp229-ssl3-san.log | head -6
echo "=== tail:"
tail -2 build/sp229-ssl3-san.log


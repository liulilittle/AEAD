set -u
cd /mnt/f/AEAD || exit 1
i=0
while [ "$i" -lt 12 ]; do
    if ! pgrep -f 'ctest -j8' >/dev/null 2>&1; then
        break
    fi
    sleep 50
    i=$((i + 1))
done
echo "=== summary:"
grep -E 'tests passed|^[[:space:]]+[0-9]+ - ' build/sp229-ssl3-san.log | head -6
echo "=== tail:"
tail -2 build/sp229-ssl3-san.log


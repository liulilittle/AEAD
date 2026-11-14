set -u
cd /mnt/f/AEAD || exit 1
rm -f build/sp229-setsid-test.log
setsid nohup bash -c 'cd /mnt/f/AEAD/build-ssl3-san && ctest -j8 > /mnt/f/AEAD/build/sp229-setsid-test.log 2>&1' \
    > /dev/null 2>&1 < /dev/null &
sleep 3
echo "launched with setsid"
ps -eo pid,sid,etime,comm | grep -E 'ctest' | head -3


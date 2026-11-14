set -u
cd /mnt/f/AEAD || exit 1
rm -f build/sp230-la-lasx.log build/sp230-irc-c0.log
setsid nohup bash -c 'cd /mnt/f/AEAD/build-la-lasx && ctest -j8 > /mnt/f/AEAD/build/sp230-la-lasx.log 2>&1' \
    > /dev/null 2>&1 < /dev/null &
setsid nohup bash -c 'cd /mnt/f/AEAD/build-irc-c0 && ctest -j8 > /mnt/f/AEAD/build/sp230-irc-c0.log 2>&1' \
    > /dev/null 2>&1 < /dev/null &
sleep 3
echo launched
ps -eo pid,sid,etime,comm | grep ctest | head -3


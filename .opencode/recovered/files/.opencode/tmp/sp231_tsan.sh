set -u
cd /mnt/f/AEAD || exit 1
rm -f build/sp231-thread-safety.log
setsid nohup bash -c 'cd /mnt/f/AEAD && bash scripts/thread-safety.sh > /mnt/f/AEAD/build/sp231-thread-safety.log 2>&1; echo "EXIT=$?" >> /mnt/f/AEAD/build/sp231-thread-safety.log' \
    > /dev/null 2>&1 < /dev/null &
sleep 5
echo launched


set -u
cd /mnt/f/AEAD || exit 1
rm -f build/sp231-install-consume.log
setsid nohup bash -c 'cd /mnt/f/AEAD && bash scripts/install-consume.sh > /mnt/f/AEAD/build/sp231-install-consume.log 2>&1; echo "EXIT=$?" >> /mnt/f/AEAD/build/sp231-install-consume.log' \
    > /dev/null 2>&1 < /dev/null &
sleep 5
echo launched
tail -3 build/sp231-install-consume.log 2>/dev/null


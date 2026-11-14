set -u
cd /mnt/f/AEAD || exit 1
rm -f build/sp231-tls1011.log
setsid nohup bash -c 'cd /mnt/f/AEAD && bash scripts/tls1011-interop.sh > /mnt/f/AEAD/build/sp231-tls1011.log 2>&1; echo "EXIT=$?" >> /mnt/f/AEAD/build/sp231-tls1011.log' \
    > /dev/null 2>&1 < /dev/null &
sleep 5
echo launched


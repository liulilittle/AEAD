set -u
cd /mnt/f/AEAD || exit 1
rm -f build/sp231-tls1011-extra.log
setsid nohup bash -c 'cd /mnt/f/AEAD && bash scripts/tls1011-extra-interop.sh > /mnt/f/AEAD/build/sp231-tls1011-extra.log 2>&1; echo "EXIT=$?" >> /mnt/f/AEAD/build/sp231-tls1011-extra.log' \
    > /dev/null 2>&1 < /dev/null &
sleep 5
echo launched


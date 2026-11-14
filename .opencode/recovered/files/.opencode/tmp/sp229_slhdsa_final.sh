set -u
cd /mnt/f/AEAD/build-ssl3-san || exit 1
start=$(date +%s)
ctest -R '^pq_slhdsa$' > /mnt/f/AEAD/build/sp229-pq-slhdsa-final.log 2>&1
rc=$?
end=$(date +%s)
echo "rc=$rc elapsed=$((end - start))s" >> /mnt/f/AEAD/build/sp229-pq-slhdsa-final.log
echo DONE >> /mnt/f/AEAD/build/sp229-pq-slhdsa-final.log


set -u
cd /mnt/f/AEAD || exit 1
echo "=== failed entries in the parallel run:"
grep -E 'SIGHUP|Failed ' build/sp229-ssl3-san.log | head -12


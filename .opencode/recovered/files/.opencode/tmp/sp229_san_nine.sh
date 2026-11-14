set -u
cd /mnt/f/AEAD || exit 1
echo "=== all SIGHUP entries in the parallel run:"
grep -E 'SIGHUP' build/sp229-ssl3-san.log | sed 's/^/  /'
echo "=== distinct test names:"
grep -E 'SIGHUP' build/sp229-ssl3-san.log | grep -oE 'Test *#[0-9]+: [^ ]+' | sort -u


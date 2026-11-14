set -u
cd /mnt/f/AEAD || exit 1
echo "=== summary block:"
grep -A14 'The following tests FAILED' build/sp229-ssl3-san.log | head -16
echo "=== any non-SIGHUP failure markers:"
grep -E '\*\*\*Failed|\*\*\*Timeout|Failed ' build/sp229-ssl3-san.log | grep -v SIGHUP | head -5


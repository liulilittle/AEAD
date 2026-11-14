set -u
cd /mnt/f/AEAD || exit 1
sleep 45
for f in build/sp225-s390x-suite.log build/sp225-rv-sha-suite.log; do
    echo "== $f"
    grep -E 'tests passed|Total Test time' "$f" | tail -2
    printf '   failed lines: '
    grep -E 'Failed|\*\*\*' "$f" | grep -v Skipped | wc -l
    grep -E 'Failed|\*\*\*' "$f" | grep -v Skipped | head -3
    printf '   running: '
    pgrep -af "ctest -j12" | wc -l
done


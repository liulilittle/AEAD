set -u
cd /mnt/f/AEAD || exit 1
echo "=== CTestTestfile timestamps:"
for d in build-bench build-eddsa build-pq build-la-lasx build-irc-c0; do
    f=$(find "$d" -maxdepth 2 -name CTestTestfile.cmake 2>/dev/null | head -1)
    printf '   %-18s %s  %s\n' "$d" "${f:-none}" "$(date -r "$f" '+%m-%d_%H:%M' 2>/dev/null)"
done
echo "=== any scheduled job / loop?"
crontab -l 2>/dev/null | head -5 || echo "   no crontab"
ls -la .opencode/tmp/*.sh 2>/dev/null | tail -5
echo "=== does build-all.sh iterate trees?"
grep -n 'ctest\|LASTTEST\|for d in' scripts/build-all.sh | head -10


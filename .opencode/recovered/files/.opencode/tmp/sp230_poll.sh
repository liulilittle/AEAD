set -u
cd /mnt/f/AEAD || exit 1
sleep 240
for f in build/sp230-la-lasx.log build/sp230-irc-c0.log; do
    echo "== $f"
    grep -cE 'SIGHUP' "$f" 2>/dev/null | sed 's/^/   sighup: /'
    grep -E 'tests passed' "$f" 2>/dev/null | sed 's/^/   /'
    tail -1 "$f" 2>/dev/null | sed 's/^/   /'
done


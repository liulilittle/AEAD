set -u
cd /mnt/f/AEAD || exit 1
for d in build-bench build-eddsa build-pq build-la-lasx build-irc-c0; do
    f="$d/Testing/Temporary/LastTest.log"
    echo "=== $d"
    printf '   mtime: '; date -r "$f" '+%Y-%m-%d %H:%M:%S'
    printf '   start/end: '; grep -m1 'Start testing' "$f" | tr -d '\n'
    printf ' | '; grep -m1 'End testing' "$f"
    printf '   tests recorded: '
    grep -cE 'Test #[0-9]+' "$f"
done


set -u
cd /mnt/f/AEAD || exit 1
for d in build-c0-debug build-ssl3-san; do
    f="$d/Testing/Temporary/LastTest.log"
    echo "=== $d"
    printf '   tests recorded: '
    grep -cE 'Test #[0-9]+' "$f"
    printf '   passed lines: '
    grep -cE '^\s*[0-9]+/[0-9]+ Test' "$f"
    grep -E 'Test #[0-9]+' "$f" | head -3 | sed 's/^/     /'
    grep -E 'Test #[0-9]+' "$f" | tail -2 | sed 's/^/     /'
done


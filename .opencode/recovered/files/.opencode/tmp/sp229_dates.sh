set -u
cd /mnt/f/AEAD || exit 1
for d in build-c0-debug build-ssl3-san build-ssl3-debug; do
    f="$d/Testing/Temporary/LastTest.log"
    echo "=== $d"
    printf '   mtime: '; date -r "$f" '+%Y-%m-%d %H:%M:%S'
    printf '   content end: '; grep -m1 'End testing' "$f"
    printf '   first line: '; head -1 "$f"
done


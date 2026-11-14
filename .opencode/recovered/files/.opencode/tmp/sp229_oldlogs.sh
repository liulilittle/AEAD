set -u
cd /mnt/f/AEAD || exit 1
for d in build-c0-debug build-ssl3-san; do
    echo "=== $d"
    f="$d/Testing/Temporary/LastTest.log"
    [ -f "$f" ] || { echo "   no log"; continue; }
    grep -E '\*\*\*Failed|\*\*\*Timeout' "$f" | head -5
    printf '   failed lines: '
    grep -cE '\*\*\*Failed' "$f"
    printf '   date: '
    grep -m1 'End testing' "$f"
done


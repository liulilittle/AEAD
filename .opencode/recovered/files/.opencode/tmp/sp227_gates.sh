set -u
cd /mnt/f/AEAD || exit 1
for s in scripts/*.sh scripts/*.py; do
    if grep -q '\-\-selftest' "$s" 2>/dev/null; then
        printf 'SELFTEST  %s\n' "$s"
    fi
done
echo "--- other entry points:"
for s in scripts/*.sh; do
    printf '%-44s ' "$s"
    grep -m1 -E '^# Usage:' "$s" | sed 's/^# Usage: *//' | cut -c1-60
    echo
done


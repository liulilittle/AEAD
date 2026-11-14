set -u
cd /mnt/f/AEAD || exit 1
for f in scripts/backend-gate-selftest.sh scripts/check-missing.sh \
         scripts/digest-ship-check.sh scripts/install-consume.sh \
         scripts/install-consume-selftest.sh scripts/qemu-sigill-selftest.sh; do
    echo "=== $f"
    grep -n -m4 -E 'ROOT|SCRIPT_DIR|cd /mnt/f/AEAD|^set ' "$f" | sed 's/^/   /'
done


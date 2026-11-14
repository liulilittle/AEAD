set -u
cd /mnt/f/AEAD || exit 1
echo "=== bash -n"
for f in scripts/check-missing.sh scripts/backend-gate-selftest.sh \
         scripts/digest-ship-check.sh scripts/install-consume.sh \
         scripts/install-consume-selftest.sh scripts/qemu-sigill-selftest.sh; do
    printf '%-44s ' "$f"
    bash -n "$f" && echo OK
done
echo
echo "=== leftover /tmp/ in scripts (excluding comments)"
grep -rn '/tmp/' scripts/*.sh | grep -v '^[a-z/.-]*:[0-9]*: *#' || echo "  none"


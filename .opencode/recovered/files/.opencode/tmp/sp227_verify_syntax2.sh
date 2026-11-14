set -u
cd /mnt/f/AEAD || exit 1
echo "=== bash -n on all patched scripts"
for f in scripts/check-missing.sh scripts/backend-gate-selftest.sh \
         scripts/digest-ship-check.sh scripts/install-consume.sh \
         scripts/install-consume-selftest.sh scripts/qemu-sigill-selftest.sh \
         scripts/qemu-refused-selftest.sh scripts/thread-safety.sh \
         scripts/tls1011-interop.sh scripts/tls1011-extra-interop.sh; do
    printf '%-44s ' "$f"
    bash -n "$f" && echo OK
done
echo
echo "=== remaining literal /tmp/ in scripts (should be none)"
grep -rn '"/tmp/\|=/tmp/\| /tmp/' scripts/*.sh | grep -v '^\S*:[0-9]*: *#' || echo "  none"


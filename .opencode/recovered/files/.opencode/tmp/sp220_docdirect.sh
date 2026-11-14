set -u
cd /mnt/f/AEAD || exit 1
echo "== direct script run (bash, no ctest), build-dir build-c0-san"
set +e
timeout 560 bash scripts/check-doc-snippets.sh --build-dir build-c0-san --run \
    > .opencode/tmp/sp220-doc-direct.log 2>&1
rc=$?
set -e
echo "rc=$rc"
tail -20 .opencode/tmp/sp220-doc-direct.log


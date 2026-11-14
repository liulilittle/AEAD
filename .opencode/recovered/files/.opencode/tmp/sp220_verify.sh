set -u
cd /mnt/f/AEAD || exit 1
echo "== san tree doc_snippets"
( cd build-c0-san && timeout 560 ctest -R doc_snippets --output-on-failure \
    > /mnt/f/AEAD/.opencode/tmp/sp220-doc-ctest.log 2>&1 )
echo "rc=$?"
tail -4 .opencode/tmp/sp220-doc-ctest.log
echo
echo "== release tree doc_snippets (must be unchanged: no flags inherited)"
( cd build-deliver && timeout 560 ctest -R doc_snippets --output-on-failure \
    > /mnt/f/AEAD/.opencode/tmp/sp220-doc-ctest-rel.log 2>&1 )
echo "rc=$?"
tail -3 .opencode/tmp/sp220-doc-ctest-rel.log
echo
echo "== direct run on release tree (flag inheritance must be empty)"
timeout 300 bash scripts/check-doc-snippets.sh --build-dir build-deliver \
    > .opencode/tmp/sp220-doc-rel.log 2>&1
echo "rc=$?"
head -2 .opencode/tmp/sp220-doc-rel.log
tail -2 .opencode/tmp/sp220-doc-rel.log


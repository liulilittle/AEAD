#!/usr/bin/env bash
cd /mnt/f/AEAD || exit 1
F=tests/soft/test_camellia.c
cp "$F" .opencode/tmp/sp331_camellia.bak
# mutate: replace the KAT loop bound with 0 (silently skip all vectors)
sed -i 's/i < KAT_CAMELLIA_COUNT/i < 0u/' "$F"
echo "--- mutated, run gate ---"
bash tests/oracle/check_kat_coverage.sh > /tmp/sp331_mut.log 2>&1
echo "mutant rc=$?"
grep -E "camellia|COVERAGE" /tmp/sp331_mut.log | head -5
# restore
cp .opencode/tmp/sp331_camellia.bak "$F"
echo "--- restored, run gate ---"
bash tests/oracle/check_kat_coverage.sh > /tmp/sp331_ok.log 2>&1
echo "restored rc=$?"
grep -E "camellia|COVERAGE" /tmp/sp331_ok.log | head -5


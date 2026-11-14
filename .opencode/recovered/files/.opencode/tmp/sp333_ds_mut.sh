#!/usr/bin/env bash
cd /mnt/f/AEAD || exit 1
F=src/soft/digest_api.c
cp "$F" .opencode/tmp/sp333_digest.bak
# mutate: inject a warning-triggering construct (unused variable)
python3 -c "
import io
p='$F'
s=io.open(p,encoding='utf-8',newline='').read()
s=s.replace('aead_digest_init','int sp333_unused = 0; (void)sp333_unused; aead_digest_init',1)
io.open(p,'w',encoding='utf-8',newline='').write(s)
"
echo "--- mutated, run gate ---"
timeout 200 bash scripts/digest-ship-check.sh > /tmp/sp333_ds.log 2>&1
echo "mutant rc=$?"
grep -E "RESULT|error|warning" /tmp/sp333_ds.log | head -5
# restore
cp .opencode/tmp/sp333_digest.bak "$F"
echo "--- restored, run gate ---"
timeout 200 bash scripts/digest-ship-check.sh > /tmp/sp333_ds_ok.log 2>&1
echo "restored rc=$?"
grep -E "RESULT" /tmp/sp333_ds_ok.log | head -3


#!/usr/bin/env bash
cd /mnt/f/AEAD || exit 1
F=src/soft/digest_api.c
cp "$F" .opencode/tmp/sp333_digest.bak
# mutate: inject a real compile error (undeclared identifier)
python3 -c "
import io
p='$F'
s=io.open(p,encoding='utf-8',newline='').read()
s=s.replace('aead_digest_init','sp333_undeclared_func()',1)
io.open(p,'w',encoding='utf-8',newline='').write(s)
"
echo "--- mutated, run gate ---"
timeout 200 bash scripts/digest-ship-check.sh > /tmp/sp333_ds2.log 2>&1
echo "mutant rc=$?"
grep -E "RESULT|error" /tmp/sp333_ds2.log | head -5
# restore
cp .opencode/tmp/sp333_digest.bak "$F"
echo "--- restored, run gate ---"
timeout 200 bash scripts/digest-ship-check.sh > /tmp/sp333_ds2_ok.log 2>&1
echo "restored rc=$?"
grep -E "RESULT" /tmp/sp333_ds2_ok.log | head -3


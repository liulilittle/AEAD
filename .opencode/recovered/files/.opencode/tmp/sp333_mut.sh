#!/usr/bin/env bash
cd /mnt/f/AEAD || exit 1
F=src/core/aead_internal.h
cp "$F" .opencode/tmp/sp333_target.bak
# mutate: inject a U+FFFD replacement char into a comment
python3 -c "
import io
p='$F'
s=io.open(p,encoding='utf-8',newline='').read()
s=s.replace('/*','/* \ufffd ',1)
io.open(p,'w',encoding='utf-8',newline='').write(s)
"
echo "--- mutated, run gate ---"
timeout 120 python3 scripts/check-text-encoding.py > /tmp/sp333_mut.log 2>&1
echo "mutant rc=$?"
grep -E "FFFD|RESULT" /tmp/sp333_mut.log | head -5
# restore
cp .opencode/tmp/sp333_target.bak "$F"
echo "--- restored, run gate ---"
timeout 120 python3 scripts/check-text-encoding.py > /tmp/sp333_ok.log 2>&1
echo "restored rc=$?"
grep -E "RESULT" /tmp/sp333_ok.log | head -3


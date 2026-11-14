#!/usr/bin/env bash
cd /mnt/f/AEAD || exit 1
F=scripts/floor-model/sha512_floor.py
cp "$F" .opencode/tmp/sp333_floor.bak
# mutate: make the model return a different floor (break the equality)
sed -i 's|return math.floor(raw \* 10000.0) / 10000.0|return math.floor(raw * 10000.0) / 10000.0 + 0.5|' "$F"
echo "--- mutated, run gate ---"
timeout 120 python3 scripts/check-floor-model.py > /tmp/sp333_fm.log 2>&1
echo "mutant rc=$?"
grep -E "CHECK|RESULT" /tmp/sp333_fm.log | head -6
# restore
cp .opencode/tmp/sp333_floor.bak "$F"
echo "--- restored, run gate ---"
timeout 120 python3 scripts/check-floor-model.py > /tmp/sp333_fm_ok.log 2>&1
echo "restored rc=$?"
grep -E "RESULT" /tmp/sp333_fm_ok.log | head -3


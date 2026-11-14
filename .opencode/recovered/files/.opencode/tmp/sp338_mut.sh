#!/usr/bin/env bash
cd /mnt/f/AEAD || exit 1
echo "=== mutate check-text-encoding.py detection ==="
F=src/core/aead_internal.h
cp "$F" .opencode/tmp/sp338_t.bak
python3 - <<'PYEOF'
import io
p='src/core/aead_internal.h'
s=io.open(p,encoding='utf-8',newline='').read()
s=s.replace('/*','/* \ufffd ',1)
io.open(p,'w',encoding='utf-8',newline='').write(s)
PYEOF
timeout 120 python3 scripts/check-text-encoding.py > /tmp/sp338_t.log 2>&1
echo "text-encoding mutant rc=$?"
grep -E "FFFD|RESULT" /tmp/sp338_t.log | head -2
cp .opencode/tmp/sp338_t.bak "$F"
echo "=== mutate digest-ship-check.sh ==="
F2=src/soft/digest_api.c
cp "$F2" .opencode/tmp/sp338_d.bak
python3 - <<'PYEOF'
import io
p='src/soft/digest_api.c'
s=io.open(p,encoding='utf-8',newline='').read()
s2=s.replace('aead_status aead_digest_init(','aead_status sp338_undeclared(',1)
assert s2!=s
io.open(p,'w',encoding='utf-8',newline='').write(s2)
PYEOF
timeout 200 bash scripts/digest-ship-check.sh > /tmp/sp338_d.log 2>&1
echo "digest-ship mutant rc=$?"
grep -E "RESULT" /tmp/sp338_d.log | head -2
cp .opencode/tmp/sp338_d.bak "$F2"
echo "=== mutate check-floor-model.py ==="
F3=scripts/floor-model/sha512_floor.py
cp "$F3" .opencode/tmp/sp338_f.bak
sed -i 's|return math.floor(raw \* 10000.0) / 10000.0|return math.floor(raw * 10000.0) / 10000.0 + 0.5|' "$F3"
timeout 120 python3 scripts/check-floor-model.py > /tmp/sp338_f.log 2>&1
echo "floor-model mutant rc=$?"
grep -E "RESULT" /tmp/sp338_f.log | head -2
cp .opencode/tmp/sp338_f.bak "$F3"
echo "=== all restored ==="


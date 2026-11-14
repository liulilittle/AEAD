#!/usr/bin/env bash
cd /mnt/f/AEAD || exit 1
F=src/soft/digest_api.c
cp "$F" .opencode/tmp/sp333_digest.bak
python3 - <<'PYEOF'
import io
p = 'src/soft/digest_api.c'
s = io.open(p, encoding='utf-8', newline='').read()
s2 = s.replace('aead_status aead_digest_init(', 'aead_status sp333_undeclared(', 1)
assert s2 != s, 'replace failed'
io.open(p, 'w', encoding='utf-8', newline='').write(s2)
PYEOF
echo "--- mutated, run gate ---"
timeout 200 bash scripts/digest-ship-check.sh > /tmp/sp333_ds3.log 2>&1
echo "mutant rc=$?"
grep -E "RESULT|FAIL|error" /tmp/sp333_ds3.log | head -5
cp .opencode/tmp/sp333_digest.bak "$F"
echo "--- restored, run gate ---"
timeout 200 bash scripts/digest-ship-check.sh > /tmp/sp333_ds3_ok.log 2>&1
echo "restored rc=$?"
grep -E "RESULT" /tmp/sp333_ds3_ok.log | head -3


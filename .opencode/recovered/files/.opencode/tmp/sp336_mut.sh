#!/usr/bin/env bash
cd /mnt/f/AEAD || exit 1
F=scripts/gen-kats.py
cp "$F" .opencode/tmp/sp336_genkats.bak
# mutate: move ROOT definition after DOCS (reproduce the original NameError)
python3 - <<'PYEOF'
import io
p = 'scripts/gen-kats.py'
s = io.open(p, encoding='utf-8', newline='').read()
old = ('HERE = os.path.dirname(os.path.abspath(__file__))\n'
       'ROOT = os.path.dirname(HERE)\n\n'
       '# Scratch for fetched authoritative documents.')
new = ('# Scratch for fetched authoritative documents.')
assert old in s, 'pattern not found'
s2 = s.replace(old, new, 1)
# reinsert ROOT after DOCS line
s2 = s2.replace('DOCS = os.environ.get("AEAD_DOCS", os.path.join(ROOT, ".opencode", "tmp", "aead-docs"))\n',
                'DOCS = os.environ.get("AEAD_DOCS", os.path.join(ROOT, ".opencode", "tmp", "aead-docs"))\n'
                'HERE = os.path.dirname(os.path.abspath(__file__))\n'
                'ROOT = os.path.dirname(HERE)\n', 1)
assert s2 != s, 'mutation failed'
io.open(p, 'w', encoding='utf-8', newline='').write(s2)
PYEOF
echo "--- mutated, run ---"
timeout 60 python3 scripts/gen-kats.py > /tmp/sp336_mut.log 2>&1
echo "mutant rc=$?"
tail -3 /tmp/sp336_mut.log
cp .opencode/tmp/sp336_genkats.bak "$F"
echo "--- restored, run ---"
timeout 60 python3 scripts/gen-kats.py > /tmp/sp336_ok.log 2>&1
echo "restored rc=$?"
tail -3 /tmp/sp336_ok.log


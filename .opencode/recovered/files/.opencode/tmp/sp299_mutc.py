#!/usr/bin/env python3
# SP299: does MUTANT C (no negation recognition) make --jobs enum {''}?
import io, os, subprocess

ROOT = '/mnt/f/AEAD'
G = os.path.join(ROOT, 'scripts/check-doc-values.py')
orig = io.open(G, encoding='utf-8', newline='').read()
mut = orig.replace("            if vals and not negation:\n", "            if vals:\n")
assert mut != orig
io.open(G, 'w', encoding='utf-8', newline='').write(mut)

# run the real gate
r = subprocess.run(['python3', G], capture_output=True, text=True, timeout=240)
print('=== MUTANT C on real tree ===')
print('rc=%d' % r.returncode)
print(r.stdout[-500:])
io.open(G, 'w', encoding='utf-8', newline='').write(orig)


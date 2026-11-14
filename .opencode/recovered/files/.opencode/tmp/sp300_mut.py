#!/usr/bin/env python3
# SP300: mutation test for check-doc-commands.py \b-blocks-./ defect.
import io, os, subprocess

ROOT = '/mnt/f/AEAD'
G = os.path.join(ROOT, 'scripts/check-doc-commands.py')
orig = io.open(G, encoding='utf-8', newline='').read()

def run_selftest():
    r = subprocess.run(['bash', os.path.join(ROOT, '.opencode/tmp/sp300_selftest.sh')],
                       capture_output=True, text=True, timeout=400)
    return r.returncode, r.stdout + r.stderr

rc, out = run_selftest()
print('=== GREEN ===')
print('  selftest rc=%d' % rc)
assert rc == 0, out[-800:]

# MUTANT A: \b before (?:bash|\./) (old defect).
mut = orig.replace(
    r"        for m in re.finditer(r'(?:\bbash|\./)\s*(scripts/[A-Za-z0-9_.-]+\.sh)', txt):",
    r"        for m in re.finditer(r'\b(?:bash|\./)\s*(scripts/[A-Za-z0-9_.-]+\.sh)', txt):")
assert mut != orig, 'anchor A not found'
io.open(G, 'w', encoding='utf-8', newline='').write(mut)
rc, out = run_selftest()
print('=== MUTANT A: \\b blocks ./ (old defect) ===')
print('  selftest rc=%d' % rc)
print('  *** SURVIVED ***' if rc == 0 else '  (KILLED)')
io.open(G, 'w', encoding='utf-8', newline='').write(orig)

rc, out = run_selftest()
print('=== GREEN: restored ===')
print('  selftest rc=%d' % rc)


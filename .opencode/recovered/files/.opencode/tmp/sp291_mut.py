#!/usr/bin/env python3
# SP291: mutation test for check-doc-macro-usage.py examples/ scan fix.
import io, os, subprocess

ROOT = '/mnt/f/AEAD'
G = os.path.join(ROOT, 'scripts/check-doc-macro-usage.py')
orig = io.open(G, encoding='utf-8', newline='').read()

def run_selftest():
    r = subprocess.run(['bash', os.path.join(ROOT, '.opencode/tmp/sp291_selftest.sh')],
                       capture_output=True, text=True, timeout=400)
    return r.returncode, r.stdout + r.stderr

rc, out = run_selftest()
print('=== GREEN ===')
print('  selftest rc=%d' % rc)
assert rc == 0, out[-800:]

# MUTANT A: drop examples/ from SOURCE_DIRS (old defect).
mut = orig.replace(
    "SOURCE_DIRS = ['src', 'tests', 'bench', 'examples']",
    "SOURCE_DIRS = ['src', 'tests', 'bench']")
assert mut != orig, 'anchor A not found'
io.open(G, 'w', encoding='utf-8', newline='').write(mut)
rc, out = run_selftest()
print('=== MUTANT A: examples/ not scanned (old defect) ===')
print('  selftest rc=%d' % rc)
print('  *** SURVIVED ***' if rc == 0 else '  (KILLED)')
io.open(G, 'w', encoding='utf-8', newline='').write(orig)

rc, out = run_selftest()
print('=== GREEN: restored ===')
print('  selftest rc=%d' % rc)


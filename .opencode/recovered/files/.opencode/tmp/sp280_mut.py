#!/usr/bin/env python3
# SP280: mutation test for check-doc-macro-usage.py empty-reason detection.
import io, os, subprocess

ROOT = '/mnt/f/AEAD'
G = os.path.join(ROOT, 'scripts/check-doc-macro-usage.py')
orig = io.open(G, encoding='utf-8', newline='').read()

def run_selftest():
    r = subprocess.run(['bash', os.path.join(ROOT, '.opencode/tmp/sp280_selftest.sh')],
                       capture_output=True, text=True, timeout=400)
    return r.returncode, r.stdout + r.stderr

rc, out = run_selftest()
print('=== GREEN ===')
print('  selftest rc=%d' % rc)
assert rc == 0, out[-800:]

# MUTANT A: empty-reason check disabled.
mut = orig.replace(
    "        reason = WHITELIST[name]\n"
    "        if not reason or not reason.strip():\n"
    "            print('FAIL whitelist: %s has an empty reason' % name)\n"
    "            problems += 1\n"
    "            continue\n",
    "")
assert mut != orig, 'anchor A not found'
io.open(G, 'w', encoding='utf-8', newline='').write(mut)
rc, out = run_selftest()
print('=== MUTANT A: empty-reason check disabled ===')
print('  selftest rc=%d' % rc)
print('  *** SURVIVED ***' if rc == 0 else '  (KILLED)')
io.open(G, 'w', encoding='utf-8', newline='').write(orig)

# MUTANT B: empty reason accepted (only None check).
mut2 = orig.replace(
    "        if not reason or not reason.strip():\n",
    "        if reason is None:\n")
assert mut2 != orig, 'anchor B not found'
io.open(G, 'w', encoding='utf-8', newline='').write(mut2)
rc, out = run_selftest()
print('=== MUTANT B: empty-string reason accepted ===')
print('  selftest rc=%d' % rc)
print('  *** SURVIVED ***' if rc == 0 else '  (KILLED)')
io.open(G, 'w', encoding='utf-8', newline='').write(orig)

rc, out = run_selftest()
print('=== GREEN: restored ===')
print('  selftest rc=%d' % rc)


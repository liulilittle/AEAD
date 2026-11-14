#!/usr/bin/env python3
# SP281: mutation test for check-doc-enums.py DEFERRED verification.
import io, os, subprocess

ROOT = '/mnt/f/AEAD'
G = os.path.join(ROOT, 'scripts/check-doc-enums.py')
orig = io.open(G, encoding='utf-8', newline='').read()

def run_selftest():
    r = subprocess.run(['bash', os.path.join(ROOT, '.opencode/tmp/sp281_selftest.sh')],
                       capture_output=True, text=True, timeout=400)
    return r.returncode, r.stdout + r.stderr

rc, out = run_selftest()
print('=== GREEN ===')
print('  selftest rc=%d' % rc)
assert rc == 0, out[-800:]

# MUTANT A: DEFERRED verification disabled (the old behaviour).
mut = orig.replace(
    "    if se == sz:\n"
    "        if deferred_here:\n"
    "            print('FAIL %s: DEFERRED entries %s do not correspond to an '\n"
    "                  'en/zh asymmetry (the pair is already identical)'\n"
    "                  % (rel, sorted(deferred_here)))\n"
    "            asym.append((os.path.relpath(en, ROOT), se, sz))\n"
    "    elif drop(se) != drop(sz):\n"
    "        asym.append((os.path.relpath(en, ROOT), se, sz))\n",
    "    if se != sz:\n"
    "        if drop(se) != drop(sz):\n"
    "            asym.append((os.path.relpath(en, ROOT), se, sz))\n")
assert mut != orig, 'anchor A not found'
io.open(G, 'w', encoding='utf-8', newline='').write(mut)
rc, out = run_selftest()
print('=== MUTANT A: DEFERRED verification disabled ===')
print('  selftest rc=%d' % rc)
print('  *** SURVIVED ***' if rc == 0 else '  (KILLED)')
io.open(G, 'w', encoding='utf-8', newline='').write(orig)

# MUTANT B: asymmetry check skipped when DEFERRED is empty (the latent defect).
mut2 = orig.replace(
    "    if se == sz:\n"
    "        if deferred_here:\n",
    "    if deferred_here:\n"
    "        if se == sz:\n")
assert mut2 != orig, 'anchor B not found'
io.open(G, 'w', encoding='utf-8', newline='').write(mut2)
rc, out = run_selftest()
print('=== MUTANT B: asymmetry check skipped when DEFERRED empty ===')
print('  selftest rc=%d' % rc)
print('  *** SURVIVED ***' if rc == 0 else '  (KILLED)')
io.open(G, 'w', encoding='utf-8', newline='').write(orig)

rc, out = run_selftest()
print('=== GREEN: restored ===')
print('  selftest rc=%d' % rc)


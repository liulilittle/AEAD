#!/usr/bin/env python3
# SP279: mutation test for check-doc-pair-consistency.py + check-doc-enum-comments.py.
import io, os, subprocess

ROOT = '/mnt/f/AEAD'
PG = os.path.join(ROOT, 'scripts/check-doc-pair-consistency.py')
EG = os.path.join(ROOT, 'scripts/check-doc-enum-comments.py')
porig = io.open(PG, encoding='utf-8', newline='').read()
eorig = io.open(EG, encoding='utf-8', newline='').read()

def run_selftest():
    r = subprocess.run(['bash', os.path.join(ROOT, '.opencode/tmp/sp279_selftest.sh')],
                       capture_output=True, text=True, timeout=400)
    return r.returncode, r.stdout + r.stderr

rc, out = run_selftest()
print('=== GREEN ===')
print('  selftest rc=%d' % rc)
assert rc == 0, out[-800:]

# MUTANT A: whitelist not verified (the old behaviour).
mut = porig.replace(
    "        wl = WHITELIST.get(stem, set())\n"
    "        differing = {k for k in range(len(eb)) if code_only(eb[k]) != code_only(zb[k])}\n"
    "        # A whitelist entry that does NOT correspond to a real difference is\n"
    "        # stale or silently expanded: it would suppress a future real drift.\n"
    "        # Verify the whitelist matches the actual differences exactly.\n"
    "        extra = wl - differing\n"
    "        if extra:\n"
    "            print('FAIL %s: whitelist entries %s do not correspond to a code '\n"
    "                  'difference (stale or silently expanded)'\n"
    "                  % (stem, sorted(extra)))\n"
    "            failures += 1\n"
    "        for k in sorted(differing - wl):\n",
    "        for k in range(len(eb)):\n"
    "            if code_only(eb[k]) != code_only(zb[k]) and k not in WHITELIST.get(stem, set()):\n")
assert mut != porig, 'anchor A not found'
io.open(PG, 'w', encoding='utf-8', newline='').write(mut)
rc, out = run_selftest()
print('=== MUTANT A: whitelist not verified ===')
print('  selftest rc=%d' % rc)
print('  *** SURVIVED ***' if rc == 0 else '  (KILLED)')
io.open(PG, 'w', encoding='utf-8', newline='').write(porig)

# MUTANT B: MEMBERISH requires 2+ chars (the old behaviour).
mut2 = eorig.replace(
    "MEMBERISH = re.compile(r'\\bAEAD_[A-Z0-9_]+\\b')",
    "MEMBERISH = re.compile(r'\\bAEAD_[A-Z0-9_]{2,}\\b')")
assert mut2 != eorig, 'anchor B not found'
io.open(EG, 'w', encoding='utf-8', newline='').write(mut2)
rc, out = run_selftest()
print('=== MUTANT B: MEMBERISH requires 2+ chars ===')
print('  selftest rc=%d' % rc)
print('  *** SURVIVED ***' if rc == 0 else '  (KILLED)')
io.open(EG, 'w', encoding='utf-8', newline='').write(eorig)

rc, out = run_selftest()
print('=== GREEN: restored ===')
print('  selftest rc=%d' % rc)


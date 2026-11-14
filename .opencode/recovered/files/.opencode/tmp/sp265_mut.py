import io, os, subprocess, sys

ROOT = '/mnt/f/AEAD'
G = os.path.join(ROOT, 'scripts/check-doc-orphans.py')
orig = io.open(G, encoding='utf-8', newline='').read()

def run_selftest():
    r = subprocess.run([sys.executable, os.path.join(ROOT, '.opencode/tmp/sp265_selftest.py')],
                       capture_output=True, text=True, timeout=120)
    return r.returncode, r.stdout + r.stderr

rc, out = run_selftest()
print('=== GREEN ===')
print('  selftest rc=%d' % rc)
assert rc == 0

# MUTANT A: src scan disabled -> a macro used only in src looks orphaned.
mut = orig.replace("    if re.search(pat, src_txt):\n        continue\n", "    if False:\n        continue\n")
assert mut != orig, 'anchor A not found'
io.open(G, 'w', encoding='utf-8', newline='').write(mut)
rc, out = run_selftest()
print('=== MUTANT A: src scan disabled ===')
print('  selftest rc=%d' % rc)
for l in out.strip().splitlines()[-2:]:
    print('  ' + l[:95])
if rc == 0:
    print('  *** SURVIVED ***')
io.open(G, 'w', encoding='utf-8', newline='').write(orig)

# MUTANT B: docs scan disabled.
mut2 = orig.replace("    if re.search(pat, docs_txt):\n        continue\n", "    if False:\n        continue\n")
assert mut2 != orig, 'anchor B not found'
io.open(G, 'w', encoding='utf-8', newline='').write(mut2)
rc, out = run_selftest()
print('=== MUTANT B: docs scan disabled ===')
print('  selftest rc=%d' % rc)
for l in out.strip().splitlines()[-2:]:
    print('  ' + l[:95])
if rc == 0:
    print('  *** SURVIVED ***')
io.open(G, 'w', encoding='utf-8', newline='').write(orig)

# MUTANT C: tests scan disabled.
mut3 = orig.replace("    if re.search(pat, tests_txt):\n        continue\n", "    if False:\n        continue\n")
assert mut3 != orig, 'anchor C not found'
io.open(G, 'w', encoding='utf-8', newline='').write(mut3)
rc, out = run_selftest()
print('=== MUTANT C: tests scan disabled ===')
print('  selftest rc=%d' % rc)
for l in out.strip().splitlines()[-2:]:
    print('  ' + l[:95])
if rc == 0:
    print('  *** SURVIVED ***')
io.open(G, 'w', encoding='utf-8', newline='').write(orig)

# MUTANT D: KNOWN whitelist ignored -> a justified macro looks new.
mut4 = orig.replace("new = [n for n, _ in orphans if n not in KNOWN]",
                    "new = [n for n, _ in orphans]")
assert mut4 != orig, 'anchor D not found'
io.open(G, 'w', encoding='utf-8', newline='').write(mut4)
rc, out = run_selftest()
print('=== MUTANT D: KNOWN whitelist ignored ===')
print('  selftest rc=%d' % rc)
for l in out.strip().splitlines()[-2:]:
    print('  ' + l[:95])
if rc == 0:
    print('  *** SURVIVED ***')
io.open(G, 'w', encoding='utf-8', newline='').write(orig)

# MUTANT E: guard exclusion disabled -> include guards reported.
mut5 = orig.replace("    if is_guard(n):\n        continue\n", "    if False:\n        continue\n")
assert mut5 != orig, 'anchor E not found'
io.open(G, 'w', encoding='utf-8', newline='').write(mut5)
rc, out = run_selftest()
print('=== MUTANT E: guard exclusion disabled ===')
print('  selftest rc=%d' % rc)
for l in out.strip().splitlines()[-2:]:
    print('  ' + l[:95])
if rc == 0:
    print('  *** SURVIVED ***')
io.open(G, 'w', encoding='utf-8', newline='').write(orig)

rc, out = run_selftest()
print('=== GREEN: restored ===')
print('  selftest rc=%d' % rc)


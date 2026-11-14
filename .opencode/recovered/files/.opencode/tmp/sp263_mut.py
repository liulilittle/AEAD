import io, os, subprocess, sys

ROOT = '/mnt/f/AEAD'
G = os.path.join(ROOT, 'scripts/check-doc-enums.py')
orig = io.open(G, encoding='utf-8', newline='').read()

def run_selftest():
    r = subprocess.run([sys.executable, os.path.join(ROOT, '.opencode/tmp/sp263_selftest.py')],
                       capture_output=True, text=True, timeout=120)
    return r.returncode, r.stdout + r.stderr

rc, out = run_selftest()
print('=== GREEN ===')
print('  selftest rc=%d' % rc)
assert rc == 0

# MUTANT A: member-name comparison disabled.
mut = orig.replace("            if set(got) != set(want):\n", "            if False:\n")
assert mut != orig, 'anchor A not found'
io.open(G, 'w', encoding='utf-8', newline='').write(mut)
rc, out = run_selftest()
print('=== MUTANT A: member-name comparison disabled ===')
print('  selftest rc=%d' % rc)
for l in out.strip().splitlines()[-2:]:
    print('  ' + l[:95])
if rc == 0:
    print('  *** SURVIVED ***')
io.open(G, 'w', encoding='utf-8', newline='').write(orig)

# MUTANT B: member-value comparison disabled.
mut2 = orig.replace("                    if got[k] != want[k]:\n", "                    if False:\n")
assert mut2 != orig, 'anchor B not found'
io.open(G, 'w', encoding='utf-8', newline='').write(mut2)
rc, out = run_selftest()
print('=== MUTANT B: member-value comparison disabled ===')
print('  selftest rc=%d' % rc)
for l in out.strip().splitlines()[-2:]:
    print('  ' + l[:95])
if rc == 0:
    print('  *** SURVIVED ***')
io.open(G, 'w', encoding='utf-8', newline='').write(orig)

# MUTANT C: name existence disabled.
mut3 = orig.replace("            if name not in hdr:\n", "            if False:\n")
assert mut3 != orig, 'anchor C not found'
io.open(G, 'w', encoding='utf-8', newline='').write(mut3)
rc, out = run_selftest()
print('=== MUTANT C: name existence disabled ===')
print('  selftest rc=%d' % rc)
for l in out.strip().splitlines()[-2:]:
    print('  ' + l[:95])
if rc == 0:
    print('  *** SURVIVED ***')
io.open(G, 'w', encoding='utf-8', newline='').write(orig)

# MUTANT D: en/zh symmetry disabled.
mut4 = orig.replace("        if drop(se) != drop(sz):\n", "        if False:\n")
assert mut4 != orig, 'anchor D not found'
io.open(G, 'w', encoding='utf-8', newline='').write(mut4)
rc, out = run_selftest()
print('=== MUTANT D: en/zh symmetry disabled ===')
print('  selftest rc=%d' % rc)
for l in out.strip().splitlines()[-2:]:
    print('  ' + l[:95])
if rc == 0:
    print('  *** SURVIVED ***')
io.open(G, 'w', encoding='utf-8', newline='').write(orig)

# MUTANT E: implicit-value resolution disabled (treat None as 0).
mut5 = orig.replace(
    "        if v is None:\n            out[name] = nxt\n",
    "        if v is None:\n            out[name] = 0\n")
assert mut5 != orig, 'anchor E not found'
io.open(G, 'w', encoding='utf-8', newline='').write(mut5)
rc, out = run_selftest()
print('=== MUTANT E: implicit-value resolution disabled ===')
print('  selftest rc=%d' % rc)
for l in out.strip().splitlines()[-2:]:
    print('  ' + l[:95])
if rc == 0:
    print('  *** SURVIVED ***')
io.open(G, 'w', encoding='utf-8', newline='').write(orig)

rc, out = run_selftest()
print('=== GREEN: restored ===')
print('  selftest rc=%d' % rc)


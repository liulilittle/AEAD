import io, os, subprocess, sys

ROOT = '/mnt/f/AEAD'
G = os.path.join(ROOT, 'scripts/check-doc-enum-comments.py')
orig = io.open(G, encoding='utf-8', newline='').read()

def run_selftest():
    r = subprocess.run([sys.executable, os.path.join(ROOT, '.opencode/tmp/sp268_selftest.py')],
                       capture_output=True, text=True, timeout=120)
    return r.returncode, r.stdout + r.stderr

rc, out = run_selftest()
print('=== GREEN ===')
print('  selftest rc=%d' % rc)
assert rc == 0

# MUTANT A: drift detection disabled.
mut = orig.replace(
    "            if MEMBERISH.search(inner):\n                drift.append((fn, m.group(3), s[:70]))\n",
    "            if False:\n                drift.append((fn, m.group(3), s[:70]))\n")
assert mut != orig, 'anchor A not found'
io.open(G, 'w', encoding='utf-8', newline='').write(mut)
rc, out = run_selftest()
print('=== MUTANT A: drift detection disabled ===')
print('  selftest rc=%d' % rc)
for l in out.strip().splitlines()[-2:]:
    print('  ' + l[:95])
if rc == 0:
    print('  *** SURVIVED ***')
io.open(G, 'w', encoding='utf-8', newline='').write(orig)

# MUTANT B: member regex loses trailing comment -> drift miscounted.
mut2 = orig.replace(
    "MEMBER = re.compile(\n"
    "    r'^[ \\t]*(?P<name>[A-Z][A-Z0-9_]*)\\s*(?:=\\s*(?P<value>[^,]+?))?\\s*,?\\s*(?:/\\*\\s*(?P<comment>.*?)\\s*\\*/)?\\s*$',\n"
    "    re.M)",
    "MEMBER = re.compile(\n"
    "    r'^[ \\t]*(?P<name>[A-Z][A-Z0-9_]*)\\s*(?:=\\s*(?P<value>[^,]+?))?\\s*,?\\s*$',\n"
    "    re.M)")
assert mut2 != orig, 'anchor B not found'
io.open(G, 'w', encoding='utf-8', newline='').write(mut2)
rc, out = run_selftest()
print('=== MUTANT B: member regex loses comment ===')
print('  selftest rc=%d' % rc)
for l in out.strip().splitlines()[-2:]:
    print('  ' + l[:95])
if rc == 0:
    print('  *** SURVIVED ***')
io.open(G, 'w', encoding='utf-8', newline='').write(orig)

# MUTANT C: multi-line opener check removed -> multi-line flagged.
mut3 = orig.replace(
    "            if line.count('/*') > line.count('*/'):\n                continue\n",
    "            if False:\n                continue\n")
assert mut3 != orig, 'anchor C not found'
io.open(G, 'w', encoding='utf-8', newline='').write(mut3)
rc, out = run_selftest()
print('=== MUTANT C: multi-line opener check removed ===')
print('  selftest rc=%d' % rc)
for l in out.strip().splitlines()[-2:]:
    print('  ' + l[:95])
if rc == 0:
    print('  *** SURVIVED ***')
io.open(G, 'w', encoding='utf-8', newline='').write(orig)

rc, out = run_selftest()
print('=== GREEN: restored ===')
print('  selftest rc=%d' % rc)


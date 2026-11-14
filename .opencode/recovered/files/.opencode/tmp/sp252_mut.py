import io, os, subprocess, sys

ROOT = '/mnt/f/AEAD'
G = os.path.join(ROOT, 'scripts/check-doc-values.py')
orig = io.open(G, encoding='utf-8', newline='').read()

def run_selftest():
    r = subprocess.run([sys.executable, os.path.join(ROOT, '.opencode/tmp/sp252_selftest.py')],
                       capture_output=True, text=True, timeout=120)
    return r.returncode, r.stdout + r.stderr

rc, out = run_selftest()
print('=== GREEN ===')
print('  selftest rc=%d' % rc)
assert rc == 0

# MUTANT A: the enum validator is ignored -> illegal values are accepted.
mut = orig.replace("    if kind == 'enum':\n        return value in validator[1]",
                   "    if kind == 'enum':\n        return True")
assert mut != orig, 'anchor A not found'
io.open(G, 'w', encoding='utf-8', newline='').write(mut)
rc, out = run_selftest()
print('=== MUTANT A: enum validator ignored ===')
print('  selftest rc=%d' % rc)
tail = out.strip().splitlines()[-2:]
for l in tail:
    print('  ' + l[:95])
if rc == 0:
    print('  *** SURVIVED ***')
io.open(G, 'w', encoding='utf-8', newline='').write(orig)

# MUTANT B: inline --flag=value form is not checked.
mut2 = orig.replace("                if '=' in a:\n                    v = a.split('=', 1)[1]",
                    "                if '=' in a:\n                    v = None")
assert mut2 != orig, 'anchor B not found'
io.open(G, 'w', encoding='utf-8', newline='').write(mut2)
rc, out = run_selftest()
print('=== MUTANT B: inline value form unchecked ===')
print('  selftest rc=%d' % rc)
tail = out.strip().splitlines()[-2:]
for l in tail:
    print('  ' + l[:95])
if rc == 0:
    print('  *** SURVIVED ***')
io.open(G, 'w', encoding='utf-8', newline='').write(orig)

rc, out = run_selftest()
print('=== GREEN: restored ===')
print('  selftest rc=%d' % rc)


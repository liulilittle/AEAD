import io, os, subprocess, sys

ROOT = '/mnt/f/AEAD'
G = os.path.join(ROOT, 'scripts/check-macro-shifts.py')
orig = io.open(G, encoding='utf-8', newline='').read()

def run_selftest():
    r = subprocess.run([sys.executable, os.path.join(ROOT, '.opencode/tmp/sp266_selftest.py')],
                       capture_output=True, text=True, timeout=120)
    return r.returncode, r.stdout + r.stderr

rc, out = run_selftest()
print('=== GREEN ===')
print('  selftest rc=%d' % rc)
assert rc == 0

# MUTANT A: guard detection disabled -> an unguarded shift passes.
mut = orig.replace("        guarded = has_guard(body)", "        guarded = True")
assert mut != orig, 'anchor A not found'
io.open(G, 'w', encoding='utf-8', newline='').write(mut)
rc, out = run_selftest()
print('=== MUTANT A: guard detection disabled ===')
print('  selftest rc=%d' % rc)
for l in out.strip().splitlines()[-2:]:
    print('  ' + l[:95])
if rc == 0:
    print('  *** SURVIVED ***')
io.open(G, 'w', encoding='utf-8', newline='').write(orig)

# MUTANT B: shift-operator stripping removed -> '>>' counts as a guard.
mut2 = orig.replace("    stripped = re.sub(r'<<|>>', ' ', body)\n", "    stripped = body\n")
assert mut2 != orig, 'anchor B not found'
io.open(G, 'w', encoding='utf-8', newline='').write(mut2)
rc, out = run_selftest()
print('=== MUTANT B: shift stripping removed ===')
print('  selftest rc=%d' % rc)
for l in out.strip().splitlines()[-2:]:
    print('  ' + l[:95])
if rc == 0:
    print('  *** SURVIVED ***')
io.open(G, 'w', encoding='utf-8', newline='').write(orig)

# MUTANT C: constant shifts reported too -> false positive.
mut3 = orig.replace(
    "        var_shifts = [(op, amt) for op, amt in shifts\n"
    "                      if not re.fullmatch(r'\\d+', amt.strip())]\n",
    "        var_shifts = shifts\n")
assert mut3 != orig, 'anchor C not found'
io.open(G, 'w', encoding='utf-8', newline='').write(mut3)
rc, out = run_selftest()
print('=== MUTANT C: constant shifts reported ===')
print('  selftest rc=%d' % rc)
for l in out.strip().splitlines()[-2:]:
    print('  ' + l[:95])
if rc == 0:
    print('  *** SURVIVED ***')
io.open(G, 'w', encoding='utf-8', newline='').write(orig)

# MUTANT D: function-like detection disabled -> object macros reported.
mut4 = orig.replace(
    "FN_MACRO = re.compile(\n"
    "    r'#define\\s+([A-Z][A-Z0-9_]*)\\s*\\(([^)]*)\\)\\s*((?:.*\\\\\\n)*.*)', re.M)",
    "FN_MACRO = re.compile(\n"
    "    r'#define\\s+([A-Z][A-Z0-9_]*)\\s*((?:.*\\\\\\n)*.*)', re.M)")
assert mut4 != orig, 'anchor D not found'
io.open(G, 'w', encoding='utf-8', newline='').write(mut4)
rc, out = run_selftest()
print('=== MUTANT D: function-like detection disabled ===')
print('  selftest rc=%d' % rc)
for l in out.strip().splitlines()[-2:]:
    print('  ' + l[:95])
if rc == 0:
    print('  *** SURVIVED ***')
io.open(G, 'w', encoding='utf-8', newline='').write(orig)

rc, out = run_selftest()
print('=== GREEN: restored ===')
print('  selftest rc=%d' % rc)


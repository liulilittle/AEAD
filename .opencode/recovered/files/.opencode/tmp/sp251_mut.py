import io, os, subprocess, sys

ROOT = '/mnt/f/AEAD'
G = os.path.join(ROOT, 'scripts/check-doc-args.py')
orig = io.open(G, encoding='utf-8', newline='').read()

def run_selftest():
    r = subprocess.run([sys.executable, os.path.join(ROOT, '.opencode/tmp/sp251_selftest.py')],
                       capture_output=True, text=True, timeout=120)
    return r.returncode, r.stdout + r.stderr

rc, out = run_selftest()
print('=== GREEN ===')
print('  selftest rc=%d' % rc)
assert rc == 0

# MUTANT A: value flags no longer consume the next token -> 'clang' is reported
# as a rejected argument (false positive).
mut = orig.replace("            if a in disp['value_flags']:\n                i += 2",
                   "            if False and a in disp['value_flags']:\n                i += 2")
assert mut != orig, 'anchor A not found'
io.open(G, 'w', encoding='utf-8', newline='').write(mut)
rc, out = run_selftest()
print('=== MUTANT A: value flags do not consume ===')
print('  selftest rc=%d' % rc)
tail = out.strip().splitlines()[-2:]
for l in tail:
    print('  ' + l[:95])
if rc == 0:
    print('  *** SURVIVED ***')
io.open(G, 'w', encoding='utf-8', newline='').write(orig)

# MUTANT B: the rejection branch is disabled -> nothing is ever reported.
mut2 = orig.replace("                print('FAIL %s: %s does not accept argument %r'\n                      % (rel, script, a))",
                    "                pass")
assert mut2 != orig, 'anchor B not found'
io.open(G, 'w', encoding='utf-8', newline='').write(mut2)
rc, out = run_selftest()
print('=== MUTANT B: rejection reporting disabled ===')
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


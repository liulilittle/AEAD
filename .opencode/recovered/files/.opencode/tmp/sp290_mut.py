#!/usr/bin/env python3
# SP290: mutation test for check-doc-macro-values.py multi-line value fix.
import io, os, subprocess

ROOT = '/mnt/f/AEAD'
G = os.path.join(ROOT, 'scripts/check-doc-macro-values.py')
orig = io.open(G, encoding='utf-8', newline='').read()

def run_selftest():
    r = subprocess.run(['bash', os.path.join(ROOT, '.opencode/tmp/sp290_selftest.sh')],
                       capture_output=True, text=True, timeout=400)
    return r.returncode, r.stdout + r.stderr

rc, out = run_selftest()
print('=== GREEN ===')
print('  selftest rc=%d' % rc)
assert rc == 0, out[-800:]

# MUTANT A: header_defines() without join_continuations (old defect).
mut = orig.replace("        txt = join_continuations(txt)\n", "", 1)
assert mut != orig, 'anchor A not found'
io.open(G, 'w', encoding='utf-8', newline='').write(mut)
rc, out = run_selftest()
print('=== MUTANT A: header value not joined (old defect) ===')
print('  selftest rc=%d' % rc)
print('  *** SURVIVED ***' if rc == 0 else '  (KILLED)')
io.open(G, 'w', encoding='utf-8', newline='').write(orig)

# MUTANT B: doc block value not joined.
mut2 = orig.replace(
    "            for m in re.finditer(r'#\\s*define\\s+([A-Za-z_][A-Za-z0-9_]*)\\s+([^\\n]+)',\n"
    "                                 join_continuations(body)):",
    "            for m in re.finditer(r'#\\s*define\\s+([A-Za-z_][A-Za-z0-9_]*)\\s+([^\\n]+)', body):")
assert mut2 != orig, 'anchor B not found'
io.open(G, 'w', encoding='utf-8', newline='').write(mut2)
rc, out = run_selftest()
print('=== MUTANT B: doc value not joined ===')
print('  selftest rc=%d' % rc)
print('  *** SURVIVED ***' if rc == 0 else '  (KILLED)')
io.open(G, 'w', encoding='utf-8', newline='').write(orig)

rc, out = run_selftest()
print('=== GREEN: restored ===')
print('  selftest rc=%d' % rc)


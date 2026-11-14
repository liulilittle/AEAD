#!/usr/bin/env python3
# SP285: mutation test for check-doc-signatures.py DECL_STAR support.
import io, os, subprocess

ROOT = '/mnt/f/AEAD'
G = os.path.join(ROOT, 'scripts/check-doc-signatures.py')
orig = io.open(G, encoding='utf-8', newline='').read()

def run_selftest():
    r = subprocess.run(['bash', os.path.join(ROOT, '.opencode/tmp/sp285_selftest.sh')],
                       capture_output=True, text=True, timeout=400)
    return r.returncode, r.stdout + r.stderr

rc, out = run_selftest()
print('=== GREEN ===')
print('  selftest rc=%d' % rc)
assert rc == 0, out[-800:]

# MUTANT A: DECL_STAR removed (the old behaviour).
mut = orig.replace(
    "\n# A declaration whose return type ends with `*` may have NO space between the\n"
    "# star and the function name (\"const char *aead_foo(...)\").  Match those too.\n"
    "DECL_STAR = re.compile(\n"
    "    r'(?:AEAD_API\\s+|static\\s+|inline\\s+|extern\\s+|const\\s+)*'\n"
    "    r'([A-Za-z_][A-Za-z0-9_ ]*\\*) *([a-z_][a-z0-9_]*)\\s*\\(([^;{]*?)\\)\\s*;',\n"
    "    re.S)\n", "")
assert mut != orig, 'anchor A not found'
io.open(G, 'w', encoding='utf-8', newline='').write(mut)
rc, out = run_selftest()
print('=== MUTANT A: DECL_STAR removed ===')
print('  selftest rc=%d' % rc)
print('  *** SURVIVED ***' if rc == 0 else '  (KILLED)')
io.open(G, 'w', encoding='utf-8', newline='').write(orig)

# MUTANT B: DECL_STAR not used for the header dict.
mut2 = orig.replace(
    "    for m in DECL_STAR.finditer(t):\n"
    "        hdr.setdefault(m.group(2), set()).add(\n"
    "            sig_of(m.group(1), m.group(2), m.group(3)))\n", "")
assert mut2 != orig, 'anchor B not found'
io.open(G, 'w', encoding='utf-8', newline='').write(mut2)
rc, out = run_selftest()
print('=== MUTANT B: DECL_STAR not used for headers ===')
print('  selftest rc=%d' % rc)
print('  *** SURVIVED ***' if rc == 0 else '  (KILLED)')
io.open(G, 'w', encoding='utf-8', newline='').write(orig)

rc, out = run_selftest()
print('=== GREEN: restored ===')
print('  selftest rc=%d' % rc)


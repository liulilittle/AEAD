#!/usr/bin/env python3
# SP304: mutation test for the shared blocks() helper.
import io, os, subprocess

ROOT = '/mnt/f/AEAD'
GATES = ['check-doc-enums.py', 'check-doc-structs.py', 'check-doc-typedefs.py']

def run_selftest():
    r = subprocess.run(['bash', os.path.join(ROOT, '.opencode/tmp/sp304_selftest.sh')],
                       capture_output=True, text=True, timeout=400)
    return r.returncode, r.stdout + r.stderr

rc, out = run_selftest()
print('=== GREEN ===')
print('  selftest rc=%d' % rc)
assert rc == 0, out[-800:]

# MUTANT A: check-doc-enums.py uses its own local copy (old duplication).
G = os.path.join(ROOT, 'scripts/check-doc-enums.py')
orig = io.open(G, encoding='utf-8', newline='').read()
mut = orig.replace(
    "# SP304: the fenced-block extractor is shared with the other doc gates.\n"
    "sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))\n"
    "from docgate_common import blocks  # noqa: E402\n",
    "def blocks(t):\n"
    "    return [m.group(1) for m in re.finditer(r'```[a-zA-Z]*\\n(.*?)```', t, re.S)]\n")
assert mut != orig, 'anchor A not found'
io.open(G, 'w', encoding='utf-8', newline='').write(mut)
rc, out = run_selftest()
print('=== MUTANT A: gate uses its own copy (old duplication) ===')
print('  selftest rc=%d' % rc)
print('  *** SURVIVED ***' if rc == 0 else '  (KILLED)')
io.open(G, 'w', encoding='utf-8', newline='').write(orig)

rc, out = run_selftest()
print('=== GREEN: restored ===')
print('  selftest rc=%d' % rc)


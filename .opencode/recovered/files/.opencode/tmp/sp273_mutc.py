#!/usr/bin/env python3
# SP273: mutation C judged by the SELFTEST, not by the aggregate on a clean tree.
# Mutant: replace the whole failure branch with `exit 0`.
import io, os, re, subprocess

ROOT = '/mnt/f/AEAD'
A = os.path.join(ROOT, 'scripts/check-doc-gates.sh')
aorig = io.open(A, encoding='utf-8', newline='').read()

def run_selftest():
    r = subprocess.run(['bash', os.path.join(ROOT, '.opencode/tmp/sp273_selftest.sh')],
                       capture_output=True, text=True, timeout=500)
    return r.returncode, r.stdout + r.stderr

rc, out = run_selftest()
print('=== GREEN ===')
print('  selftest rc=%d' % rc)
assert rc == 0, out[-800:]

old = (
    'if [ "$fail" -ne 0 ]; then\n'
    '    printf \'\\nRESULT: FAIL -- at least one documentation/code gate failed\\n\'\n'
    '    exit 1\n'
    'fi\n'
)
cmut = aorig.replace(old, 'exit 0\n')
assert cmut != aorig, 'anchor C not found'
io.open(A, 'w', encoding='utf-8', newline='').write(cmut)
rc, out = run_selftest()
print('=== MUTANT C: aggregate always exits 0 ===')
print('  selftest rc=%d' % rc)
print('  *** SURVIVED ***' if rc == 0 else '  (selftest catches it; KILLED)')
io.open(A, 'w', encoding='utf-8', newline='').write(aorig)

rc, out = run_selftest()
print('=== GREEN: restored ===')
print('  selftest rc=%d' % rc)


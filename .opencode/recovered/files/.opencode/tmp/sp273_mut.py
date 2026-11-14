#!/usr/bin/env python3
# SP273: final mutation suite for the documentation/code gates registration.
# Judged by the SELFTEST (which asserts stage registration, aggregate PASS,
# failure propagation, and gate-list coverage), never by the aggregate alone.
import io, os, subprocess

ROOT = '/mnt/f/AEAD'
G = os.path.join(ROOT, 'scripts/build-all.sh')
A = os.path.join(ROOT, 'scripts/check-doc-gates.sh')
orig = io.open(G, encoding='utf-8', newline='').read()
aorig = io.open(A, encoding='utf-8', newline='').read()

def run_selftest():
    r = subprocess.run(['bash', os.path.join(ROOT, '.opencode/tmp/sp273_selftest.sh')],
                       capture_output=True, text=True, timeout=500)
    return r.returncode, r.stdout + r.stderr

rc, out = run_selftest()
print('=== GREEN ===')
print('  selftest rc=%d' % rc)
assert rc == 0, out[-800:]

# MUTANT A: stage removed from build-all.sh.
mut = orig.replace('run_stage "documentation/code gates" ./scripts/check-doc-gates.sh\n', '')
assert mut != orig, 'anchor A not found'
io.open(G, 'w', encoding='utf-8', newline='').write(mut)
rc, out = run_selftest()
print('=== MUTANT A: stage removed from build-all.sh ===')
print('  selftest rc=%d' % rc)
print('  *** SURVIVED ***' if rc == 0 else '  (KILLED)')
io.open(G, 'w', encoding='utf-8', newline='').write(orig)

# MUTANT B: one gate dropped from the aggregate.
amut = aorig.replace('    check-doc-macro-usage.py\n', '')
assert amut != aorig, 'anchor B not found'
io.open(A, 'w', encoding='utf-8', newline='').write(amut)
rc, out = run_selftest()
print('=== MUTANT B: check-doc-macro-usage dropped ===')
print('  selftest rc=%d' % rc)
print('  *** SURVIVED ***' if rc == 0 else '  (KILLED)')
io.open(A, 'w', encoding='utf-8', newline='').write(aorig)

# MUTANT C: aggregate always exits 0.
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
print('  *** SURVIVED ***' if rc == 0 else '  (KILLED)')
io.open(A, 'w', encoding='utf-8', newline='').write(aorig)

rc, out = run_selftest()
print('=== GREEN: restored ===')
print('  selftest rc=%d' % rc)


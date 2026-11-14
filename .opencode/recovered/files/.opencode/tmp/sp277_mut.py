#!/usr/bin/env python3
# SP277: mutation test for check-doc-macro-values.py.
import io, os, subprocess

ROOT = '/mnt/f/AEAD'
G = os.path.join(ROOT, 'scripts/check-doc-macro-values.py')
orig = io.open(G, encoding='utf-8', newline='').read()

def run_selftest():
    r = subprocess.run(['bash', os.path.join(ROOT, '.opencode/tmp/sp277_selftest.sh')],
                       capture_output=True, text=True, timeout=400)
    return r.returncode, r.stdout + r.stderr

rc, out = run_selftest()
print('=== GREEN ===')
print('  selftest rc=%d' % rc)
assert rc == 0, out[-800:]

# MUTANT A: ghost macro silently skipped (the old behaviour).
mut = orig.replace(
    "                if name not in hdr:\n"
    "                    # The doc inlines a macro the header does not define: a\n"
    "                    # ghost.  Silently skipping it would let a stale doc name\n"
    "                    # survive forever, so FAIL and name the macro.\n"
    "                    checked += 1\n"
    "                    failures += 1\n",
    "                if name not in hdr:\n"
    "                    continue\n")
assert mut != orig, 'anchor A not found'
io.open(G, 'w', encoding='utf-8', newline='').write(mut)
rc, out = run_selftest()
print('=== MUTANT A: ghost macro silently skipped ===')
print('  selftest rc=%d' % rc)
print('  *** SURVIVED ***' if rc == 0 else '  (KILLED)')
io.open(G, 'w', encoding='utf-8', newline='').write(orig)

# MUTANT B: ghost macro not counted in `checked`.
mut2 = orig.replace(
    "                    checked += 1\n"
    "                    failures += 1\n"
    "                    print('FAIL %s block %d: %s' % (f, k, name))\n",
    "                    failures += 1\n"
    "                    print('FAIL %s block %d: %s' % (f, k, name))\n")
assert mut2 != orig, 'anchor B not found'
io.open(G, 'w', encoding='utf-8', newline='').write(mut2)
rc, out = run_selftest()
print('=== MUTANT B: ghost macro not counted ===')
print('  selftest rc=%d' % rc)
print('  *** SURVIVED ***' if rc == 0 else '  (KILLED)')
io.open(G, 'w', encoding='utf-8', newline='').write(orig)

rc, out = run_selftest()
print('=== GREEN: restored ===')
print('  selftest rc=%d' % rc)


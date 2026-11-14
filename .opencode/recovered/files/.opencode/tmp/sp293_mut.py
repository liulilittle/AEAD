#!/usr/bin/env python3
# SP293: mutation test for check-doc-pair-consistency.py (# strip + guide scan).
import io, os, subprocess

ROOT = '/mnt/f/AEAD'
G = os.path.join(ROOT, 'scripts/check-doc-pair-consistency.py')
orig = io.open(G, encoding='utf-8', newline='').read()

def run_selftest():
    r = subprocess.run(['bash', os.path.join(ROOT, '.opencode/tmp/sp293_selftest.sh')],
                       capture_output=True, text=True, timeout=400)
    return r.returncode, r.stdout + r.stderr

rc, out = run_selftest()
print('=== GREEN ===')
print('  selftest rc=%d' % rc)
assert rc == 0, out[-800:]

# MUTANT A: no '#' comment stripping (old defect).
mut = orig.replace(
    "        # A '#' comment (CMake/shell) is a translation, not code: strip it.\n"
    "        # A '#' inside a string literal is not a comment, so only strip when\n"
    "        # the '#' is preceded by start-of-line or whitespace.\n"
    "        s = re.sub(r'(^|\\s)#[^\\n]*$', '', s)\n"
    "        s = s.strip()\n"
    "        if s:\n"
    "            out.append(s)\n",
    "        out.append(s)\n")
assert mut != orig, 'anchor A not found'
io.open(G, 'w', encoding='utf-8', newline='').write(mut)
rc, out = run_selftest()
print('=== MUTANT A: no # stripping (old defect) ===')
print('  selftest rc=%d' % rc)
print('  *** SURVIVED ***' if rc == 0 else '  (KILLED)')
io.open(G, 'w', encoding='utf-8', newline='').write(orig)

# MUTANT B: guide dir not scanned (old defect).
mut2 = orig.replace(
    "    dirs = [os.path.join(ROOT, 'docs/api'), os.path.join(ROOT, 'docs'),\n"
    "            os.path.join(ROOT, 'docs/guide')]",
    "    dirs = [os.path.join(ROOT, 'docs/api'), os.path.join(ROOT, 'docs')]")
assert mut2 != orig, 'anchor B not found'
io.open(G, 'w', encoding='utf-8', newline='').write(mut2)
rc, out = run_selftest()
print('=== MUTANT B: guide not scanned (old defect) ===')
print('  selftest rc=%d' % rc)
print('  *** SURVIVED ***' if rc == 0 else '  (KILLED)')
io.open(G, 'w', encoding='utf-8', newline='').write(orig)

rc, out = run_selftest()
print('=== GREEN: restored ===')
print('  selftest rc=%d' % rc)


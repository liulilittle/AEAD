#!/usr/bin/env python3
# SP294: mutation test for check-doc-commands.py recursive docs scan fix.
import io, os, subprocess

ROOT = '/mnt/f/AEAD'
G = os.path.join(ROOT, 'scripts/check-doc-commands.py')
orig = io.open(G, encoding='utf-8', newline='').read()

def run_selftest():
    r = subprocess.run(['bash', os.path.join(ROOT, '.opencode/tmp/sp294_selftest.sh')],
                       capture_output=True, text=True, timeout=400)
    return r.returncode, r.stdout + r.stderr

rc, out = run_selftest()
print('=== GREEN ===')
print('  selftest rc=%d' % rc)
assert rc == 0, out[-800:]

# MUTANT A: only top-level docs/*.md (old defect).
mut = orig.replace(
    "    d = os.path.join(ROOT, 'docs')\n"
    "    for dirpath, dirnames, filenames in os.walk(d):\n"
    "        dirnames[:] = [x for x in dirnames if x not in ('CMakeFiles',)]\n"
    "        for f in sorted(filenames):\n"
    "            if f.endswith('.md'):\n"
    "                out.append(os.path.join(dirpath, f))\n"
    "    return out",
    "    d = os.path.join(ROOT, 'docs')\n"
    "    for f in sorted(os.listdir(d)):\n"
    "        if f.endswith('.md'):\n"
    "            out.append(os.path.join(d, f))\n"
    "    return out")
assert mut != orig, 'anchor A not found'
io.open(G, 'w', encoding='utf-8', newline='').write(mut)
rc, out = run_selftest()
print('=== MUTANT A: top-level docs only (old defect) ===')
print('  selftest rc=%d' % rc)
print('  *** SURVIVED ***' if rc == 0 else '  (KILLED)')
io.open(G, 'w', encoding='utf-8', newline='').write(orig)

rc, out = run_selftest()
print('=== GREEN: restored ===')
print('  selftest rc=%d' % rc)


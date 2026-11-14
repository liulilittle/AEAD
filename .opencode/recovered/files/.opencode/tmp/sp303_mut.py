#!/usr/bin/env python3
# SP303: mutation test for the shared documented_files() helper.
# Mutant: revert one gate to its own copy (the old duplication), then verify
# the shared helper is no longer used by that gate.
import io, os, subprocess

ROOT = '/mnt/f/AEAD'
GATES = ['check-doc-args.py', 'check-doc-commands.py', 'check-doc-values.py']

def run_selftest():
    r = subprocess.run(['bash', os.path.join(ROOT, '.opencode/tmp/sp303_selftest.sh')],
                       capture_output=True, text=True, timeout=400)
    return r.returncode, r.stdout + r.stderr

rc, out = run_selftest()
print('=== GREEN ===')
print('  selftest rc=%d' % rc)
assert rc == 0, out[-800:]

# MUTANT A: check-doc-args.py uses its own local copy instead of the import.
G = os.path.join(ROOT, 'scripts/check-doc-args.py')
orig = io.open(G, encoding='utf-8', newline='').read()
mut = orig.replace(
    "# SP303: the documented-file scan lives in docgate_common so every gate sees\n"
    "# the same set; a scan root added to one copy used to be silently absent from the rest.\n"
    "sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))\n"
    "from docgate_common import documented_files  # noqa: E402\n",
    "def documented_files():\n"
    "    out = [os.path.join(ROOT, 'README.md')]\n"
    "    d = os.path.join(ROOT, 'docs')\n"
    "    for dirpath, dirnames, filenames in os.walk(d):\n"
    "        dirnames[:] = [x for x in dirnames if x not in ('CMakeFiles',)]\n"
    "        for f in sorted(filenames):\n"
    "            if f.endswith('.md'):\n"
    "                out.append(os.path.join(dirpath, f))\n"
    "    return out\n")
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


#!/usr/bin/env python3
# SP292: mutation test for check-doc-args.py Usage-continuation fix.
import io, os, subprocess

ROOT = '/mnt/f/AEAD'
G = os.path.join(ROOT, 'scripts/check-doc-args.py')
orig = io.open(G, encoding='utf-8', newline='').read()

def run_selftest():
    r = subprocess.run(['bash', os.path.join(ROOT, '.opencode/tmp/sp292_selftest.sh')],
                       capture_output=True, text=True, timeout=400)
    return r.returncode, r.stdout + r.stderr

rc, out = run_selftest()
print('=== GREEN ===')
print('  selftest rc=%d' % rc)
assert rc == 0, out[-800:]

# MUTANT A: only the first Usage line (old blind spot).
mut = orig.replace(
    "    block = [lines[start]]\n"
    "    for line in lines[start + 1:]:\n"
    "        s = line.strip()\n"
    "        # A continuation line starts with '#' (the block is a comment block);\n"
    "        # a bare '#' ends it, and a non-comment line ends it too.\n"
    "        if s.startswith('#') and s != '#':\n"
    "            block.append(line)\n"
    "        else:\n"
    "            break\n",
    "    block = [lines[start]]\n")
assert mut != orig, 'anchor A not found'
io.open(G, 'w', encoding='utf-8', newline='').write(mut)
rc, out = run_selftest()
print('=== MUTANT A: first Usage line only (old blind spot) ===')
print('  selftest rc=%d' % rc)
print('  *** SURVIVED ***' if rc == 0 else '  (KILLED)')
io.open(G, 'w', encoding='utf-8', newline='').write(orig)

rc, out = run_selftest()
print('=== GREEN: restored ===')
print('  selftest rc=%d' % rc)


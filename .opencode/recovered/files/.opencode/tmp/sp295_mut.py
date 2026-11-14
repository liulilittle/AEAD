#!/usr/bin/env python3
# SP295: mutation test for check-doc-enum-comments.py multi-line comment fix.
import io, os, subprocess

ROOT = '/mnt/f/AEAD'
G = os.path.join(ROOT, 'scripts/check-doc-enum-comments.py')
orig = io.open(G, encoding='utf-8', newline='').read()

def run_selftest():
    r = subprocess.run(['bash', os.path.join(ROOT, '.opencode/tmp/sp295_selftest.sh')],
                       capture_output=True, text=True, timeout=400)
    return r.returncode, r.stdout + r.stderr

rc, out = run_selftest()
print('=== GREEN ===')
print('  selftest rc=%d' % rc)
assert rc == 0, out[-800:]

# MUTANT A: no in_comment state (old defect).
mut = orig.replace(
    "        member_lines = set()\n"
    "        in_comment = False\n"
    "        for ln, line in enumerate(body.splitlines()):\n"
    "            s = line.strip()\n"
    "            # Track multi-line comment state across lines: a continuation\n"
    "            # line that does not start with '*' would otherwise be processed\n"
    "            # as a member line (a comma inside the comment would split it).\n"
    "            if in_comment:\n"
    "                if '*/' in s:\n"
    "                    in_comment = False\n"
    "                continue\n"
    "            if '/*' in s and '*/' not in s:\n"
    "                in_comment = True\n"
    "                continue\n"
    "            if not s or s.startswith('/*') or s.startswith('*'):\n"
    "                continue\n",
    "        member_lines = set()\n"
    "        for ln, line in enumerate(body.splitlines()):\n"
    "            s = line.strip()\n"
    "            if not s or s.startswith('/*') or s.startswith('*'):\n"
    "                continue\n")
assert mut != orig, 'anchor A not found'
io.open(G, 'w', encoding='utf-8', newline='').write(mut)
rc, out = run_selftest()
print('=== MUTANT A: no in_comment state (old defect) ===')
print('  selftest rc=%d' % rc)
print('  *** SURVIVED ***' if rc == 0 else '  (KILLED)')
io.open(G, 'w', encoding='utf-8', newline='').write(orig)

rc, out = run_selftest()
print('=== GREEN: restored ===')
print('  selftest rc=%d' % rc)


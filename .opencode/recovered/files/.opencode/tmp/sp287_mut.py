#!/usr/bin/env python3
# SP287: mutation test for check-doc-enum-comments.py multi-member support.
import io, os, subprocess

ROOT = '/mnt/f/AEAD'
G = os.path.join(ROOT, 'scripts/check-doc-enum-comments.py')
orig = io.open(G, encoding='utf-8', newline='').read()

def run_selftest():
    r = subprocess.run(['bash', os.path.join(ROOT, '.opencode/tmp/sp287_selftest.sh')],
                       capture_output=True, text=True, timeout=400)
    return r.returncode, r.stdout + r.stderr

rc, out = run_selftest()
print('=== GREEN ===')
print('  selftest rc=%d' % rc)
assert rc == 0, out[-800:]

# MUTANT A: revert to single-member MEMBER.finditer (the old blind spot).
mut = orig.replace(
    "        for ln, line in enumerate(body.splitlines()):\n"
    "            s = line.strip()\n"
    "            if not s or s.startswith('/*') or s.startswith('*'):\n"
    "                continue\n"
    "            parts = split_members(line)\n",
    "        for mm in MEMBER.finditer(body):\n"
    "            members_total += 1\n"
    "            if mm.group('comment'):\n"
    "                member_lines.add(body.count('\\n', 0, mm.start()))\n"
    "        for ln, line in enumerate(body.splitlines()):\n"
    "            s = line.strip()\n"
    "            if not s or s.startswith('/*') or s.startswith('*'):\n"
    "                continue\n"
    "            parts = split_members(line)\n")
assert mut != orig, 'anchor A not found'
io.open(G, 'w', encoding='utf-8', newline='').write(mut)
rc, out = run_selftest()
print('=== MUTANT A: single-member finditer (old blind spot) ===')
print('  selftest rc=%d' % rc)
print('  *** SURVIVED ***' if rc == 0 else '  (KILLED)')
io.open(G, 'w', encoding='utf-8', newline='').write(orig)

# MUTANT B: no comment re-attachment (the 55 false positives).
mut2 = orig.replace(
    "                if ps.startswith('/*') and ps.endswith('*/'):\n"
    "                    if pi > 0 and MEMBER.match(parts[pi - 1]):\n"
    "                        member_lines.add(ln)\n"
    "                    continue\n",
    "                if ps.startswith('/*') and ps.endswith('*/'):\n"
    "                    continue\n")
assert mut2 != orig, 'anchor B not found'
io.open(G, 'w', encoding='utf-8', newline='').write(mut2)
rc, out = run_selftest()
print('=== MUTANT B: no comment re-attachment ===')
print('  selftest rc=%d' % rc)
print('  *** SURVIVED ***' if rc == 0 else '  (KILLED)')
io.open(G, 'w', encoding='utf-8', newline='').write(orig)

rc, out = run_selftest()
print('=== GREEN: restored ===')
print('  selftest rc=%d' % rc)


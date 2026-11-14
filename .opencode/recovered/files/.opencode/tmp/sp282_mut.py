#!/usr/bin/env python3
# SP282: mutation test for check-doc-field-comments.py AEAD_ALIGN recognition.
import io, os, subprocess

ROOT = '/mnt/f/AEAD'
G = os.path.join(ROOT, 'scripts/check-doc-field-comments.py')
orig = io.open(G, encoding='utf-8', newline='').read()

def run_selftest():
    r = subprocess.run(['bash', os.path.join(ROOT, '.opencode/tmp/sp282_selftest.sh')],
                       capture_output=True, text=True, timeout=400)
    return r.returncode, r.stdout + r.stderr

rc, out = run_selftest()
print('=== GREEN ===')
print('  selftest rc=%d' % rc)
assert rc == 0, out[-800:]

# MUTANT A: AEAD_ALIGN prefix no longer recognised (the old behaviour).
mut = orig.replace(
    "    r'^[ \\t]*(?:AEAD_ALIGN\\([^)]*\\)\\s*)?'\n",
    "    r'^[ \\t]*'\n")
assert mut != orig, 'anchor A not found'
io.open(G, 'w', encoding='utf-8', newline='').write(mut)
rc, out = run_selftest()
print('=== MUTANT A: AEAD_ALIGN prefix not recognised ===')
print('  selftest rc=%d' % rc)
print('  *** SURVIVED ***' if rc == 0 else '  (KILLED)')
io.open(G, 'w', encoding='utf-8', newline='').write(orig)

# MUTANT B: gap report no longer lists AEAD_ALIGN fields.
mut2 = orig.replace(
    "            if mm.group('comment'):\n"
    "                field_comment_lines.add(body.count('\\n', 0, mm.start()))\n",
    "            if mm.group('comment'):\n"
    "                field_comment_lines.add(body.count('\\n', 0, mm.start()))\n"
    "        pass\n")
assert mut2 != orig, 'anchor B not found'
io.open(G, 'w', encoding='utf-8', newline='').write(mut2)
rc, out = run_selftest()
print('=== MUTANT B: gap report broken ===')
print('  selftest rc=%d' % rc)
print('  *** SURVIVED ***' if rc == 0 else '  (KILLED)')
io.open(G, 'w', encoding='utf-8', newline='').write(orig)

rc, out = run_selftest()
print('=== GREEN: restored ===')
print('  selftest rc=%d' % rc)


#!/usr/bin/env python3
# SP286: mutation test for check-internal-comments.py multi-line + body-skip.
import io, os, subprocess

ROOT = '/mnt/f/AEAD'
G = os.path.join(ROOT, 'scripts/check-internal-comments.py')
orig = io.open(G, encoding='utf-8', newline='').read()

def run_selftest():
    r = subprocess.run(['bash', os.path.join(ROOT, '.opencode/tmp/sp286_selftest.sh')],
                       capture_output=True, text=True, timeout=400)
    return r.returncode, r.stdout + r.stderr

rc, out = run_selftest()
print('=== GREEN ===')
print('  selftest rc=%d' % rc)
assert rc == 0, out[-800:]

# MUTANT A: revert to per-line .match() (the old blind spot).
mut = orig.replace(
    "    start_line = {}\n"
    "    for m in INLINE.finditer(text):\n"
    "        ln = text.count('\\n', 0, m.start())\n"
    "        start_line[ln] = m.group(1)\n",
    "    start_line = {}\n"
    "    for _ln, _line in enumerate(lines):\n"
    "        _m = INLINE.match(_line)\n"
    "        if _m:\n"
    "            start_line[_ln] = _m.group(1)\n")
assert mut != orig, 'anchor A not found'
io.open(G, 'w', encoding='utf-8', newline='').write(mut)
rc, out = run_selftest()
print('=== MUTANT A: per-line match (old blind spot) ===')
print('  selftest rc=%d' % rc)
print('  *** SURVIVED ***' if rc == 0 else '  (KILLED)')
io.open(G, 'w', encoding='utf-8', newline='').write(orig)

# MUTANT B: no body-skip in the walk-back.
mut2 = orig.replace(
    "                if any(a < j <= b for a, b in extents.items() if a != idx):\n"
    "                    j -= 1\n"
    "                    continue\n", "")
assert mut2 != orig, 'anchor B not found'
io.open(G, 'w', encoding='utf-8', newline='').write(mut2)
rc, out = run_selftest()
print('=== MUTANT B: no body-skip ===')
print('  selftest rc=%d' % rc)
print('  *** SURVIVED ***' if rc == 0 else '  (KILLED)')
io.open(G, 'w', encoding='utf-8', newline='').write(orig)

# MUTANT C: no blank-line skip.
mut3 = orig.replace(
    "                if s == '':\n"
    "                    j -= 1\n"
    "                    continue\n", "")
assert mut3 != orig, 'anchor C not found'
io.open(G, 'w', encoding='utf-8', newline='').write(mut3)
rc, out = run_selftest()
print('=== MUTANT C: no blank-line skip ===')
print('  selftest rc=%d' % rc)
print('  *** SURVIVED ***' if rc == 0 else '  (KILLED)')
io.open(G, 'w', encoding='utf-8', newline='').write(orig)

rc, out = run_selftest()
print('=== GREEN: restored ===')
print('  selftest rc=%d' % rc)


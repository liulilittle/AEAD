#!/usr/bin/env python3
# SP305: mutation test for the unified blocks() helper.
import io, os, subprocess

ROOT = '/mnt/f/AEAD'

def run_selftest():
    r = subprocess.run(['bash', os.path.join(ROOT, '.opencode/tmp/sp305_selftest.sh')],
                       capture_output=True, text=True, timeout=400)
    return r.returncode, r.stdout + r.stderr

rc, out = run_selftest()
print('=== GREEN ===')
print('  selftest rc=%d' % rc)
assert rc == 0, out[-800:]

# MUTANT A: revert blocks() to the old list-based ```-only version (old defect).
G = os.path.join(ROOT, 'scripts/docgate_common.py')
orig = io.open(G, encoding='utf-8', newline='').read()
start = orig.index('def blocks(t):')
end = orig.index('            yield')
end = orig.index('\n', end) + 1
old_blocks = (
    'def blocks(t):\n'
    '    """Body of every triple-backtick fenced code block."""\n'
    "    return [m.group(1) for m in re.finditer(r'```[a-zA-Z]*\\n(.*?)```', t, re.S)]\n"
)
mut = orig[:start] + old_blocks + orig[end:]
assert mut != orig, 'anchor A not found'
io.open(G, 'w', encoding='utf-8', newline='').write(mut)
rc, out = run_selftest()
print('=== MUTANT A: old list-based ```-only blocks (old defect) ===')
print('  selftest rc=%d' % rc)
print('  *** SURVIVED ***' if rc == 0 else '  (KILLED)')
io.open(G, 'w', encoding='utf-8', newline='').write(orig)

rc, out = run_selftest()
print('=== GREEN: restored ===')
print('  selftest rc=%d' % rc)


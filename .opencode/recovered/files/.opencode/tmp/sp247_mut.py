import io, os, subprocess

ROOT = '/mnt/f/AEAD'
G = os.path.join(ROOT, 'scripts/check-tree-coverage.sh')
orig = io.open(G, encoding='utf-8', newline='').read()

lines = []

def run_selftest():
    r = subprocess.run(['bash', G, '--selftest'], capture_output=True, text=True, timeout=300)
    return r.returncode, (r.stdout + r.stderr)

rc, out = run_selftest()
lines.append('=== GREEN: selftest ===')
lines.append('  rc=%d' % rc)
assert rc == 0

# MUTANT: drop the nested empty/build exclusion.
mut = orig.replace('        */empty/build/) continue ;;\n', '')
assert mut != orig, 'anchor not found'
io.open(G, 'w', encoding='utf-8', newline='').write(mut)
rc, out = run_selftest()
lines.append('=== MUTANT: nested empty/build exclusion dropped ===')
lines.append('  selftest rc=%d' % rc)
for l in out.splitlines():
    if 'SELFTEST FAIL' in l:
        lines.append('  ' + l.strip()[:95])
if rc == 0:
    lines.append('  *** SURVIVED ***')
io.open(G, 'w', encoding='utf-8', newline='').write(orig)

rc, out = run_selftest()
lines.append('=== GREEN: restored ===')
lines.append('  rc=%d' % rc)

io.open(os.path.join(ROOT, 'build/sp247-mutation.log'), 'w', encoding='utf-8', newline='').write('\n'.join(lines) + '\n')
print('\n'.join(lines))


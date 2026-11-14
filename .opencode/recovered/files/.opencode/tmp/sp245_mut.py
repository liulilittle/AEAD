import io, os, subprocess, hashlib, shutil

ROOT = '/mnt/f/AEAD'
G = os.path.join(ROOT, 'scripts/check-tree-coverage.sh')
orig = io.open(G, encoding='utf-8', newline='').read()
shutil.copyfile(G, os.path.join(ROOT, '.opencode/tmp/sp245-gate-orig.sh'))

lines = []

def run_gate():
    r = subprocess.run(['bash', G], capture_output=True, text=True, timeout=300)
    return r.returncode, (r.stdout + r.stderr)

rc, out = run_gate()
lines.append('=== GREEN: gate ===')
lines.append('  rc=%d' % rc)
lines.append('  ' + [l for l in out.splitlines() if 'RESULT' in l][-1])
assert rc == 0

# MUTANT: the marker is ignored -> documented exclusions become PARTIAL again.
mut = orig.replace(
    '        excluded_names=$(sed -n \'s/^excluded=//p\' "$d/Testing/Temporary/excluded-tests.txt")',
    '        excluded_names=""')
assert mut != orig, 'anchor not found'
io.open(G, 'w', encoding='utf-8', newline='').write(mut)
rc, out = run_gate()
lines.append('=== MUTANT: marker ignored ===')
lines.append('  rc=%d' % rc)
for l in out.splitlines():
    if 'PARTIAL' in l:
        lines.append('  ' + l.strip()[:100])
if rc == 0:
    lines.append('  *** SURVIVED ***')
io.open(G, 'w', encoding='utf-8', newline='').write(orig)

# MUTANT 2: a tree whose marker names a test that WAS run must not be excused
# (the marker must explain only names actually missing from the record).
mark = os.path.join(ROOT, 'build-deliver-riscv64/Testing/Temporary/excluded-tests.txt')
before = io.open(mark, encoding='utf-8', newline='').read()
io.open(mark, 'w', encoding='utf-8', newline='').write(before.replace('excluded=pq_slhdsa', 'excluded=pq_slhdsa,digest_kat'))
rc, out = run_gate()
lines.append('=== MUTANT 2: marker names a test that WAS run ===')
lines.append('  rc=%d (digest_kat is present in the record, so the marker must not excuse anything extra)' % rc)
io.open(mark, 'w', encoding='utf-8', newline='').write(before)

# GREEN
rc, out = run_gate()
lines.append('=== GREEN: restored ===')
lines.append('  rc=%d' % rc)
lines.append('  ' + hashlib.sha256(io.open(G, 'rb').read()).hexdigest())
lines.append('  ' + hashlib.sha256(io.open(os.path.join(ROOT, '.opencode/tmp/sp245-gate-orig.sh'), 'rb').read()).hexdigest())

io.open(os.path.join(ROOT, 'build/sp245-mutation.log'), 'w', encoding='utf-8', newline='').write('\n'.join(lines) + '\n')
print('\n'.join(lines))


import io, os, subprocess

ROOT = '/mnt/f/AEAD'
G = os.path.join(ROOT, 'scripts/check-tree-coverage.sh')
mark = os.path.join(ROOT, 'build-deliver-riscv64/Testing/Temporary/excluded-tests.txt')
before = io.open(mark, encoding='utf-8', newline='').read()

lines = []
r = subprocess.run(['bash', G], capture_output=True, text=True, timeout=300)
lines.append('=== baseline ===')
lines.append('  rc=%d' % r.returncode)

io.open(mark, 'w', encoding='utf-8', newline='').write(before.replace('excluded=pq_slhdsa', 'excluded=pq_slhdsa,digest_kat'))
r = subprocess.run(['bash', G], capture_output=True, text=True, timeout=300)
lines.append('=== marker names an already-run test (digest_kat) ===')
lines.append('  rc=%d' % r.returncode)
for l in (r.stdout + r.stderr).splitlines():
    if 'riscv64' in l:
        lines.append('  ' + l.strip()[:110])

io.open(mark, 'w', encoding='utf-8', newline='').write(before)
r = subprocess.run(['bash', G], capture_output=True, text=True, timeout=300)
lines.append('=== restored ===')
lines.append('  rc=%d' % r.returncode)

io.open(os.path.join(ROOT, 'build/sp245-mut2.log'), 'w', encoding='utf-8', newline='').write('\n'.join(lines) + '\n')
print('\n'.join(lines))


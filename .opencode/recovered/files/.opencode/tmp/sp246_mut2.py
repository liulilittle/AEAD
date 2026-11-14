import io, os, subprocess, hashlib

ROOT = '/mnt/f/AEAD'
G = os.path.join(ROOT, 'scripts/check-tree-coverage.sh')
orig = io.open(G, encoding='utf-8', newline='').read()

lines = []

def run_gate():
    r = subprocess.run(['bash', G], capture_output=True, text=True, timeout=300)
    return r.returncode, (r.stdout + r.stderr)

rc, out = run_gate()
lines.append('=== GREEN ===')
lines.append('  rc=%d' % rc)
assert rc == 0

# STRONG MUTANT: the exclusion match always succeeds, so every documented
# exclusion is accepted and `unexplained` stays 0 -- a partial run whose
# missing tests happen to be named in the marker would pass.
mut = orig.replace('            *" $m "*) : ;;', '            *) : ;;')
assert mut != orig, 'anchor not found'
io.open(G, 'w', encoding='utf-8', newline='').write(mut)
rc, out = run_gate()
lines.append('=== STRONG MUTANT: exclusion match always succeeds ===')
lines.append('  rc=%d' % rc)
for l in out.splitlines():
    if 'PARTIAL' in l or 'OK ' in l and 'exclusion' in l:
        lines.append('  ' + l.strip()[:95])
if rc == 0:
    lines.append('  *** SURVIVED ***')
io.open(G, 'w', encoding='utf-8', newline='').write(orig)

# SECOND MUTANT: PARTIAL never fails (the pre-SP240 behaviour).
mut2 = orig.replace('        partial=$((partial + 1))\n    elif [ -n "$shortfall" ]; then',
                    '        :\n    elif [ -n "$shortfall" ]; then')
assert mut2 != orig, 'anchor 2 not found'
io.open(G, 'w', encoding='utf-8', newline='').write(mut2)
rc, out = run_gate()
lines.append('=== MUTANT B: PARTIAL not counted ===')
lines.append('  rc=%d' % rc)
if rc == 0:
    lines.append('  *** SURVIVED ***')
io.open(G, 'w', encoding='utf-8', newline='').write(orig)

rc, out = run_gate()
lines.append('=== GREEN: restored ===')
lines.append('  rc=%d' % rc)
lines.append('  ' + hashlib.sha256(io.open(G, 'rb').read()).hexdigest())

io.open(os.path.join(ROOT, 'build/sp246-mutation.log'), 'w', encoding='utf-8', newline='').write('\n'.join(lines) + '\n')
print('\n'.join(lines))


import io, os, subprocess, hashlib, shutil

ROOT = '/mnt/f/AEAD'
G = os.path.join(ROOT, 'scripts/check-tree-coverage.sh')
orig = io.open(G, encoding='utf-8', newline='').read()
shutil.copyfile(G, os.path.join(ROOT, '.opencode/tmp/sp246-gate-orig.sh'))

lines = []

def run_gate():
    r = subprocess.run(['bash', G], capture_output=True, text=True, timeout=300)
    return r.returncode, (r.stdout + r.stderr)

rc, out = run_gate()
lines.append('=== GREEN: gate ===')
lines.append('  rc=%d' % rc)
lines.append('  ' + [l for l in out.splitlines() if 'RESULT' in l][-1])
assert rc == 0

# MUTANT 1: narrow the glob back to the old pattern (build/wsl-* only) --
# the six build/<name> trees become invisible again.
mut = orig.replace('for d in "${ROOT}"/build-* "${ROOT}"/build/*/; do',
                   'for d in "${ROOT}"/build-* "${ROOT}"/build/wsl-*; do')
assert mut != orig, 'anchor 1 not found'
io.open(G, 'w', encoding='utf-8', newline='').write(mut)
rc, out = run_gate()
lines.append('=== MUTANT 1: glob narrowed back ===')
lines.append('  rc=%d (expect 0 -- the trees are simply invisible, which is the bug)' % rc)
lines.append('  checked=%s' % [l for l in out.splitlines() if 'test-bearing' in l][-1])
if rc != 0:
    lines.append('  (unexpectedly red)')
io.open(G, 'w', encoding='utf-8', newline='').write(orig)

# MUTANT 2: ignore the exclusion marker (count-only verdict).
mut = orig.replace('''    excluded_names=""
    shortfall=""''', '''    excluded_names=""
    shortfall=""
    unexplained=0
    for m in ""; do :; done''')
# simpler: force unexplained to the shortfall size
mut = orig.replace('        unexplained=$((unexplained + 1))', '        unexplained=$((unexplained + 1)) # mutant')
mut2 = orig.replace('            *) unexplained=$((unexplained + 1)) ;;', '            *) unexplained=$((unexplained + 100)) ;;')
assert mut2 != orig, 'anchor 2 not found'
io.open(G, 'w', encoding='utf-8', newline='').write(mut2)
rc, out = run_gate()
lines.append('=== MUTANT 2: any undocumented shortfall fails ===')
lines.append('  rc=%d' % rc)
for l in out.splitlines():
    if 'PARTIAL' in l:
        lines.append('  ' + l.strip()[:95])
if rc == 0:
    lines.append('  *** SURVIVED ***')
io.open(G, 'w', encoding='utf-8', newline='').write(orig)

# GREEN
rc, out = run_gate()
lines.append('=== GREEN: restored ===')
lines.append('  rc=%d' % rc)
lines.append('  ' + hashlib.sha256(io.open(G, 'rb').read()).hexdigest())
lines.append('  ' + hashlib.sha256(io.open(os.path.join(ROOT, '.opencode/tmp/sp246-gate-orig.sh'), 'rb').read()).hexdigest())

io.open(os.path.join(ROOT, 'build/sp246-mutation.log'), 'w', encoding='utf-8', newline='').write('\n'.join(lines) + '\n')
print('\n'.join(lines))


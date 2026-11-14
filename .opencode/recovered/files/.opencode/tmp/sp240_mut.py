import io, subprocess, hashlib, shutil

G = 'scripts/check-tree-coverage.sh'
orig = io.open(G, encoding='utf-8', newline='').read()
shutil.copyfile(G, '.opencode/tmp/sp240-gate-orig.sh')

def run_selftest():
    r = subprocess.run(['bash', G, '--selftest'], capture_output=True, text=True, timeout=300)
    return r.returncode, (r.stdout + r.stderr)

def restore():
    io.open(G, 'w', encoding='utf-8', newline='').write(orig)

lines = []
rc, out = run_selftest()
lines.append('=== GREEN baseline ===')
lines.append('  rc=%d (expect 0)' % rc)
lines.append('  ' + out.strip().splitlines()[-1])
assert rc == 0, 'baseline not green'

mutants = [
    ('MUTANT 1: partial branch prints PASS instead of FAIL',
     '    echo "RESULT: FAIL -- $partial tree(s) have a partial last record; a later ctest -R/-N invocation replaces the full-run record"',
     '    echo "RESULT: PASS (mutant) -- $partial tree(s) have a partial last record"'),
    ('MUTANT 2: --warn-partial waives everything, including GAPs',
     'if [ "$WARN_PARTIAL" -eq 1 ]; then',
     'if [ "$WARN_PARTIAL" -eq 1 ] || true; then'),
    ('MUTANT 3: PARTIAL record swallowed (not counted)',
     '        partial=$((partial + 1))',
     '        : # mutant: partial swallowed'),
    ('MUTANT 4: GAP branch never counted',
     '        printf \'GAP      %-34s tests=%-4s LastTest.log records 0 tests\\n\' "$name" "$n" >> "$LOG"\n        gaps=$((gaps + 1))',
     '        printf \'GAP      %-34s tests=%-4s LastTest.log records 0 tests\\n\' "$name" "$n" >> "$LOG"\n        : # mutant: gap swallowed'),
    ('MUTANT 5: OK branch never reached (recorded always < n)',
     '    elif [ "${recorded:-0}" -lt "$n" ]; then',
     '    elif true; then'),
]

for name, old, new in mutants:
    restore()
    s = io.open(G, encoding='utf-8', newline='').read()
    n = s.count(old)
    if n != 1:
        lines.append('=== %s ===' % name)
        lines.append('  ANCHOR NOT UNIQUE: %d matches -- SKIPPED' % n)
        continue
    io.open(G, 'w', encoding='utf-8', newline='').write(s.replace(old, new, 1))
    r = subprocess.run(['bash', '-n', G], capture_output=True, text=True)
    if r.returncode != 0:
        lines.append('=== %s ===' % name)
        lines.append('  mutant does not compile (D-317: invalid mutation) -- SKIPPED')
        continue
    rc, out = run_selftest()
    verdict = 'KILLED' if rc != 0 else '*** SURVIVED ***'
    lines.append('=== %s ===' % name)
    lines.append('  selftest rc=%d -> %s' % (rc, verdict))
    tail = [l for l in out.strip().splitlines() if 'SELFTEST' in l or 'RESULT' in l]
    for l in tail[-2:]:
        lines.append('  ' + l)

restore()
rc, out = run_selftest()
lines.append('=== GREEN: restored ===')
lines.append('  rc=%d (expect 0)' % rc)
lines.append('  ' + out.strip().splitlines()[-1])
lines.append('=== byte-identical restore ===')
lines.append('  ' + hashlib.sha256(io.open(G, 'rb').read()).hexdigest())
lines.append('  ' + hashlib.sha256(io.open('.opencode/tmp/sp240-gate-orig.sh', 'rb').read()).hexdigest())
lines.append('=== DONE ===')
io.open('build/sp240-mutation.log', 'w', encoding='utf-8', newline='').write('\n'.join(lines) + '\n')
print('\n'.join(lines))


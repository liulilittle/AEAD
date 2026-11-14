import io, os, subprocess, hashlib, shutil

ROOT = '/mnt/f/AEAD'
G = os.path.join(ROOT, 'scripts', 'perf-floor-gate.sh')
orig = io.open(G, encoding='utf-8', newline='').read()
shutil.copyfile(G, os.path.join(ROOT, '.opencode/tmp/sp244-gate-orig.sh'))

lines = []

def run_selftest():
    r = subprocess.run(['bash', G, '--selftest'], capture_output=True, text=True, timeout=400)
    return r.returncode, (r.stdout + r.stderr)

rc, out = run_selftest()
lines.append('=== GREEN: selftest ===')
lines.append('  rc=%d' % rc)
lines.append('  ' + [l for l in out.splitlines() if 'SELFTEST' in l][-1])
assert rc == 0

# MUTANT 1: delete the lasttest_backup/lasttest_restore pair around ctest -N.
mut = orig.replace('lasttest_backup\nAVAILABLE_TESTS=', 'AVAILABLE_TESTS=')
mut = mut.replace('AVAILABLE_TESTS=$(cd "$BUILD" && ctest -N 2>/dev/null | sed -n \'s/^ *Test *#[0-9][0-9]*: //p\')\nlasttest_restore',
                  'AVAILABLE_TESTS=$(cd "$BUILD" && ctest -N 2>/dev/null | sed -n \'s/^ *Test *#[0-9][0-9]*: //p\')')
assert mut != orig, 'anchor 1 not found'
io.open(G, 'w', encoding='utf-8', newline='').write(mut)
rc, out = run_selftest()
lines.append('=== MUTANT 1: no backup around ctest -N ===')
lines.append('  selftest rc=%d' % rc)
for l in out.splitlines():
    if 'lasttest' in l and 'FAIL' in l:
        lines.append('  ' + l.strip())
if rc == 0:
    lines.append('  *** SURVIVED ***')
io.open(G, 'w', encoding='utf-8', newline='').write(orig)

# MUTANT 2: delete the pair inside run_ctest_suite.
mut = orig.replace('    lasttest_backup\n    t0=$(date +%s)', '    t0=$(date +%s)')
mut = mut.replace('    fi\n    lasttest_restore\n', '    fi\n')
assert mut != orig, 'anchor 2 not found'
io.open(G, 'w', encoding='utf-8', newline='').write(mut)
rc, out = run_selftest()
lines.append('=== MUTANT 2: no backup inside run_ctest_suite ===')
lines.append('  selftest rc=%d' % rc)
for l in out.splitlines():
    if 'lasttest' in l and 'FAIL' in l:
        lines.append('  ' + l.strip())
if rc == 0:
    lines.append('  *** SURVIVED ***')
io.open(G, 'w', encoding='utf-8', newline='').write(orig)

# GREEN
rc, out = run_selftest()
lines.append('=== GREEN: restored ===')
lines.append('  rc=%d' % rc)
lines.append('  ' + hashlib.sha256(io.open(G, 'rb').read()).hexdigest())
lines.append('  ' + hashlib.sha256(io.open(os.path.join(ROOT, '.opencode/tmp/sp244-gate-orig.sh'), 'rb').read()).hexdigest())

io.open(os.path.join(ROOT, 'build/sp244-mutation.log'), 'w', encoding='utf-8', newline='').write('\n'.join(lines) + '\n')
print('\n'.join(lines))


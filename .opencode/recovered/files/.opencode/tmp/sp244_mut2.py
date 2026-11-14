import io, os, subprocess, hashlib, shutil

ROOT = '/mnt/f/AEAD'
G = os.path.join(ROOT, 'scripts', 'perf-floor-gate.sh')
orig = io.open(G, encoding='utf-8', newline='').read()
shutil.copyfile(G, os.path.join(ROOT, '.opencode/tmp/sp244-gate-orig2.sh'))

lines = []

def run_selftest():
    r = subprocess.run(['bash', G, '--selftest'], capture_output=True, text=True, timeout=400)
    return r.returncode, (r.stdout + r.stderr)

rc, out = run_selftest()
lines.append('=== GREEN: selftest ===')
lines.append('  rc=%d' % rc)
lines.append('  ' + [l for l in out.splitlines() if 'SELFTEST' in l][-1])
assert rc == 0

# MUTANT 1: run_ctest_preserving stops preserving (the pre-SP244 behaviour).
mut = orig.replace('''run_ctest_preserving() {
    local rc
    lasttest_backup
    ( cd "$BUILD" && ctest "$@" )
    rc=$?
    lasttest_restore
    return "$rc"
}''', '''run_ctest_preserving() {
    local rc
    ( cd "$BUILD" && ctest "$@" )
    rc=$?
    return "$rc"
}''')
assert mut != orig, 'anchor 1 not found'
io.open(G, 'w', encoding='utf-8', newline='').write(mut)
rc, out = run_selftest()
lines.append('=== MUTANT 1: run_ctest_preserving does not preserve ===')
lines.append('  selftest rc=%d' % rc)
for l in out.splitlines():
    if 'lasttest' in l and ('FAIL' in l or 'PASS' in l):
        lines.append('  ' + l.strip())
if rc == 0:
    lines.append('  *** SURVIVED ***')
io.open(G, 'w', encoding='utf-8', newline='').write(orig)

# MUTANT 2: the VERBOSE branch in run_ctest_suite keeps its own (unpreserved)
# ctest call instead of using the wrapper.
mut = orig.replace('''    if [ "$VERBOSE" -eq 1 ]; then
        lasttest_backup
        ( cd "$BUILD" && ctest -R "^${suite}$" -V --output-on-failure ) 2>&1 | tee "$log"
        rc=${PIPESTATUS[0]}
        lasttest_restore
    else
        run_ctest_preserving -R "^${suite}$" -V --output-on-failure >"$log" 2>&1
        rc=$?
    fi''', '''    if [ "$VERBOSE" -eq 1 ]; then
        ( cd "$BUILD" && ctest -R "^${suite}$" -V --output-on-failure ) 2>&1 | tee "$log"
        rc=${PIPESTATUS[0]}
    else
        run_ctest_preserving -R "^${suite}$" -V --output-on-failure >"$log" 2>&1
        rc=$?
    fi''')
assert mut != orig, 'anchor 2 not found'
io.open(G, 'w', encoding='utf-8', newline='').write(mut)
rc, out = run_selftest()
lines.append('=== MUTANT 2: VERBOSE branch bypasses the wrapper ===')
lines.append('  selftest rc=%d (the selftest drives the non-verbose path only)' % rc)
if rc == 0:
    lines.append('  *** SURVIVED *** (the verbose path is not covered -- record as a gap)')
io.open(G, 'w', encoding='utf-8', newline='').write(orig)

# GREEN
rc, out = run_selftest()
lines.append('=== GREEN: restored ===')
lines.append('  rc=%d' % rc)
lines.append('  ' + hashlib.sha256(io.open(G, 'rb').read()).hexdigest())
lines.append('  ' + hashlib.sha256(io.open(os.path.join(ROOT, '.opencode/tmp/sp244-gate-orig2.sh'), 'rb').read()).hexdigest())

io.open(os.path.join(ROOT, 'build/sp244-mutation.log'), 'w', encoding='utf-8', newline='').write('\n'.join(lines) + '\n')
print('\n'.join(lines))


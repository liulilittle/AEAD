import io, os, subprocess, sys

ROOT = '/mnt/f/AEAD'
G = os.path.join(ROOT, 'scripts/check-cxx-overhead.sh')
orig = io.open(G, encoding='utf-8', newline='').read()

def run_selftest():
    r = subprocess.run([sys.executable, os.path.join(ROOT, '.opencode/tmp/sp253_selftest.py')],
                       capture_output=True, text=True, timeout=180)
    return r.returncode, r.stdout + r.stderr

rc, out = run_selftest()
print('=== GREEN ===')
print('  selftest rc=%d' % rc)
assert rc == 0

guard = '''case "${REPS}" in
    ''|*[!0-9]*) echo "error: --reps needs a positive integer, got '${REPS}'" >&2; exit 2 ;;
esac
[ "${REPS}" -gt 0 ] || { echo "error: --reps must be > 0, got '${REPS}'" >&2; exit 2; }
'''
assert guard in orig, 'guard not found'
io.open(G, 'w', encoding='utf-8', newline='').write(orig.replace(guard, ''))
try:
    rc, out = run_selftest()
    print('=== MUTANT: guard removed from the real script ===')
    print('  selftest rc=%d' % rc)
    tail = (out).strip().splitlines()[-2:]
    for l in tail:
        print('  ' + l[:95])
    if rc == 0:
        print('  *** SURVIVED ***')
finally:
    io.open(G, 'w', encoding='utf-8', newline='').write(orig)

rc, out = run_selftest()
print('=== GREEN: restored ===')
print('  selftest rc=%d' % rc)


import io, os, subprocess, sys

ROOT = '/mnt/f/AEAD'
G1 = os.path.join(ROOT, 'tests/digest/bench_digest.c')
G2 = os.path.join(ROOT, 'tests/pubkey/bench_ed25519.c')

def run_selftest():
    r = subprocess.run([sys.executable, os.path.join(ROOT, '.opencode/tmp/sp255_selftest.py')],
                       capture_output=True, text=True, timeout=180)
    return r.returncode, r.stdout + r.stderr

def rebuild():
    r = subprocess.run(['cmake', '--build', os.path.join(ROOT, 'build/wsl-release-native'),
                        '--parallel', '16', '--target', 'bench_digest', 'bench_ed25519'],
                       capture_output=True, text=True, timeout=300)
    return r.returncode

orig1 = io.open(G1, encoding='utf-8', newline='').read()
orig2 = io.open(G2, encoding='utf-8', newline='').read()

rc, out = run_selftest()
print('=== GREEN ===')
print('  selftest rc=%d' % rc)
assert rc == 0

# MUTANT A: remove the end-pointer check from bench_digest.
mut = orig1.replace("end == argv[1] || ", "").replace("end == argv[2] || ", "")
assert mut != orig1, 'anchor A not found'
io.open(G1, 'w', encoding='utf-8', newline='').write(mut)
try:
    rc_b = rebuild()
    print('=== MUTANT A: bench_digest end-check removed (build rc=%d) ===' % rc_b)
    if rc_b == 0:
        rc, out = run_selftest()
        print('  selftest rc=%d' % rc)
        tail = out.strip().splitlines()[-2:]
        for l in tail:
            print('  ' + l[:95])
        if rc == 0:
            print('  *** SURVIVED ***')
    else:
        print('  (build failed: the mutation did not compile)')
finally:
    io.open(G1, 'w', encoding='utf-8', newline='').write(orig1)
    rebuild()

# MUTANT B: remove the leading-minus check from bench_ed25519.
mut2 = orig2.replace(" || argv[1][0] == '-'", "").replace(" || argv[2][0] == '-'", "")
assert mut2 != orig2, 'anchor B not found'
io.open(G2, 'w', encoding='utf-8', newline='').write(mut2)
try:
    rc_b = rebuild()
    print('=== MUTANT B: bench_ed25519 minus-check removed (build rc=%d) ===' % rc_b)
    if rc_b == 0:
        rc, out = run_selftest()
        print('  selftest rc=%d' % rc)
        tail = out.strip().splitlines()[-2:]
        for l in tail:
            print('  ' + l[:95])
        if rc == 0:
            print('  *** SURVIVED ***')
    else:
        print('  (build failed)')
finally:
    io.open(G2, 'w', encoding='utf-8', newline='').write(orig2)
    rebuild()

rc, out = run_selftest()
print('=== GREEN: restored ===')
print('  selftest rc=%d' % rc)


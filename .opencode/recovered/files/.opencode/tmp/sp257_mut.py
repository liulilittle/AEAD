import io, os, subprocess, sys

ROOT = '/mnt/f/AEAD'
G = os.path.join(ROOT, 'bench/bench_common.c')

def run_selftest():
    r = subprocess.run([sys.executable, os.path.join(ROOT, '.opencode/tmp/sp257_selftest.py')],
                       capture_output=True, text=True, timeout=600)
    return r.returncode, r.stdout + r.stderr

def rebuild():
    r = subprocess.run(['cmake', '--build', os.path.join(ROOT, 'build/wsl-release-native'),
                        '--parallel', '16', '--target', 'aead_perf_bench'],
                       capture_output=True, text=True, timeout=300)
    return r.returncode

orig = io.open(G, encoding='utf-8', newline='').read()

rc, out = run_selftest()
print('=== GREEN ===')
print('  selftest rc=%d' % rc)
assert rc == 0

# MUTANT A: the upper bound is removed from --reps -> `--reps 100000000` hangs.
mut = orig.replace("bench_parse_bounded(argv[++i], &v, 0, BENCH_MAX_REPS)",
                   "bench_parse_bounded(argv[++i], &v, 0, 0)")
assert mut != orig, 'anchor A not found'
io.open(G, 'w', encoding='utf-8', newline='').write(mut)
try:
    rc_b = rebuild()
    print('=== MUTANT A: --reps bound removed (build rc=%d) ===' % rc_b)
    if rc_b == 0:
        rc, out = run_selftest()
        print('  selftest rc=%d' % rc)
        for l in out.strip().splitlines()[-2:]:
            print('  ' + l[:95])
        if rc == 0:
            print('  *** SURVIVED ***')
finally:
    io.open(G, 'w', encoding='utf-8', newline='').write(orig)
    rebuild()

# MUTANT B: the --lengths bound is removed -> `--lengths 1073741824` hangs.
mut2 = orig.replace("if (end == p || v > BENCH_MAX_LENGTH) {", "if (end == p) {")
assert mut2 != orig, 'anchor B not found'
io.open(G, 'w', encoding='utf-8', newline='').write(mut2)
try:
    rc_b = rebuild()
    print('=== MUTANT B: --lengths bound removed (build rc=%d) ===' % rc_b)
    if rc_b == 0:
        rc, out = run_selftest()
        print('  selftest rc=%d' % rc)
        for l in out.strip().splitlines()[-2:]:
            print('  ' + l[:95])
        if rc == 0:
            print('  *** SURVIVED ***')
finally:
    io.open(G, 'w', encoding='utf-8', newline='').write(orig)
    rebuild()

rc, out = run_selftest()
print('=== GREEN: restored ===')
print('  selftest rc=%d' % rc)


import io, os, subprocess, sys

ROOT = '/mnt/f/AEAD'
G = os.path.join(ROOT, 'bench/bench_common.c')

def run_selftest():
    r = subprocess.run([sys.executable, os.path.join(ROOT, '.opencode/tmp/sp258_selftest.py')],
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

# MUTANT A: the combined work check is removed -> the over-work combos hang.
mut = orig.replace('        if ((unsigned long)o->reps * longest > BENCH_MAX_WORK) {',
                   '        if (0) {')
assert mut != orig, 'anchor A not found'
io.open(G, 'w', encoding='utf-8', newline='').write(mut)
try:
    rc_b = rebuild()
    print('=== MUTANT A: combined work check removed (build rc=%d) ===' % rc_b)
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

# MUTANT B: the work cap is raised 100x -> `--reps 1000 --lengths 4 MiB` passes
# (measured ~110 s) and the hang returns.
mut2 = orig.replace("#define BENCH_MAX_WORK ((unsigned long)1000u * 1048576u)",
                    "#define BENCH_MAX_WORK ((unsigned long)100000u * 1048576u)")
assert mut2 != orig, 'anchor B not found'
io.open(G, 'w', encoding='utf-8', newline='').write(mut2)
try:
    rc_b = rebuild()
    print('=== MUTANT B: work cap raised 100x (build rc=%d) ===' % rc_b)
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


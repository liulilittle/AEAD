import io, os, subprocess, sys

ROOT = '/mnt/f/AEAD'
G = os.path.join(ROOT, 'bench/bench_common.c')

def run_selftest():
    r = subprocess.run([sys.executable, os.path.join(ROOT, '.opencode/tmp/sp256_selftest.py')],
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

# MUTANT A: the trailing-garbage check is removed -> "65536x" parses as 65536.
mut = orig.replace("if (end == s || *end != '\\0') {", "if (end == s) {")
assert mut != orig, 'anchor A not found'
io.open(G, 'w', encoding='utf-8', newline='').write(mut)
try:
    rc_b = rebuild()
    print('=== MUTANT A: trailing-garbage check removed (build rc=%d) ===' % rc_b)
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

# MUTANT B: --warmup accepts 0 (the original behaviour) -> the regression
# returns for `--warmup notanumber` (parses as 0).
mut2 = orig.replace("bench_parse_nonnegative(argv[++i], &v, 1)", "bench_parse_nonnegative(argv[++i], &v, 1)")
# instead, make warmup skip validation entirely
mut2 = orig.replace('''            /* --warmup 0 is legal and means "no warm-up" (used by the tests). */
            if (bench_parse_nonnegative(argv[++i], &v, 1) != 0) {''',
                    '''            if (0) {''')
assert mut2 != orig, 'anchor B not found'
io.open(G, 'w', encoding='utf-8', newline='').write(mut2)
try:
    rc_b = rebuild()
    print('=== MUTANT B: --warmup validation skipped (build rc=%d) ===' % rc_b)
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


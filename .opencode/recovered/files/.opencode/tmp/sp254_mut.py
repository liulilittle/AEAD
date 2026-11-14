import io, os, subprocess, sys

ROOT = '/mnt/f/AEAD'
G = os.path.join(ROOT, 'tests/cxx/bench_cxx_overhead.cpp')
orig = io.open(G, encoding='utf-8', newline='').read()

def run_selftest():
    r = subprocess.run([sys.executable, os.path.join(ROOT, '.opencode/tmp/sp254_selftest.py')],
                       capture_output=True, text=True, timeout=180)
    return r.returncode, r.stdout + r.stderr

rc, out = run_selftest()
print('=== GREEN ===')
print('  selftest rc=%d' % rc)
assert rc == 0

# MUTANT A: the leading-minus guard is removed -> "-1" parses as ULONG_MAX and
# crashes (the original bug).
minus_guard = '''    /* strtoul accepts a leading '-' and returns the wrapped value, so "-1"
     * would parse as ULONG_MAX and then abort in the vector allocation. */
    if (s[0] == '-') {
        std::fprintf(stderr, "error: %s needs a positive integer, got '%s'\\n",
                     what, s);
        return false;
    }
'''
assert minus_guard in orig, 'minus guard not found'
io.open(G, 'w', encoding='utf-8', newline='').write(orig.replace(minus_guard, ''))
try:
    rc, out = run_selftest()
    print('=== MUTANT A: leading-minus guard removed ===')
    print('  selftest rc=%d' % rc)
    tail = (out).strip().splitlines()[-2:]
    for l in tail:
        print('  ' + l[:95])
    if rc == 0:
        print('  *** SURVIVED ***')
finally:
    io.open(G, 'w', encoding='utf-8', newline='').write(orig)

# MUTANT B: the whole parse_positive helper is replaced by the original
# strtoul/strtol code -> garbage silently becomes 0.
old_impl = '''    unsigned long size = 65536UL;
    unsigned long reps = 31UL;
    if (argc > 1 && !parse_positive(argv[1], size, "size")) {
        return 2;
    }
    if (argc > 2 && !parse_positive(argv[2], reps, "reps")) {
        return 2;
    }'''
new_impl = '''    const std::size_t size =
        (argc > 1) ? (std::size_t)std::strtoul(argv[1], nullptr, 10) : 65536u;
    const int reps_i =
        (argc > 2) ? (int)std::strtol(argv[2], nullptr, 10) : 31;
    const std::size_t reps_n = static_cast<std::size_t>(reps_i > 0 ? reps_i : 31);
    (void)reps_n;'''
assert old_impl in orig, 'new impl not found'
io.open(G, 'w', encoding='utf-8', newline='').write(orig.replace(old_impl, new_impl))
try:
    rc, out = run_selftest()
    print('=== MUTANT B: original strtoul code restored ===')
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


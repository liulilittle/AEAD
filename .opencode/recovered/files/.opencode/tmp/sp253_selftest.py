#!/usr/bin/env python3
# SP253: selftest for the --reps guard in the REAL script.
#
# The real script runs the benchmark, so a legal --reps value ends in the 2%
# threshold check (rc 0 or 1 depending on noise).  What this selftest pins is
# the GUARD's behaviour: an illegal value must exit 2 naming --reps, and must
# do so BEFORE the benchmark runs (no "median of" line in the output).
import io, os, shutil, subprocess, sys

ROOT = '/mnt/f/AEAD'
REAL = os.path.join(ROOT, 'scripts/check-cxx-overhead.sh')
FIX = os.path.join(ROOT, '.opencode/tmp/reps-guard-fixture')
shutil.rmtree(FIX, ignore_errors=True)
os.makedirs(os.path.join(FIX, 'scripts'))


def run(script, args):
    r = subprocess.run(['bash', script] + args, capture_output=True, text=True, timeout=90)
    return r.returncode, r.stdout + r.stderr


def check_guard(script, label, expect_guard):
    print('=== %s ===' % label)
    for bad in ['notanumber', '0', '-1', '3.5']:
        rc, out = run(script, ['--reps', bad])
        print('  --reps %-12r rc=%d  %s' % (bad, rc, out.strip().splitlines()[0][:60] if out.strip() else ''))
        if expect_guard:
            assert rc == 2, 'illegal value %r must be rejected: %s' % (bad, out[:80])
            assert '--reps' in out, 'error must name --reps'
            assert 'median of' not in out, \
                'rejection must happen BEFORE the benchmark runs'
        else:
            assert rc != 2 or '--reps' not in out, \
                'the guard-removed copy must NOT reject (that is the bug)'
    print('  OK')


check_guard(REAL, 'real script (unmodified)', expect_guard=True)

src = io.open(REAL, encoding='utf-8').read()
guard = '''case "${REPS}" in
    ''|*[!0-9]*) echo "error: --reps needs a positive integer, got '${REPS}'" >&2; exit 2 ;;
esac
[ "${REPS}" -gt 0 ] || { echo "error: --reps must be > 0, got '${REPS}'" >&2; exit 2; }
'''
assert guard in src, 'guard text not found in the real script'
mutated = src.replace(guard, '')
assert mutated != src
mut_path = os.path.join(FIX, 'scripts/mutated.sh')
io.open(mut_path, 'w', encoding='utf-8', newline='').write(mutated)

check_guard(mut_path, 'mutated script (guard removed)', expect_guard=False)

print()
print('SELFTEST: PASS -- the real script rejects illegal --reps before running '
      'the benchmark; the guard-removed copy does not')


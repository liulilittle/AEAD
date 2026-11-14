import hashlib
import io
import subprocess
import sys

P = 'scripts/assert-relative-baseline.py'
orig = io.open(P, encoding='utf-8', newline='').read()
orig_sha = hashlib.sha256(orig.encode('utf-8')).hexdigest()
print('orig sha256', orig_sha)

MUTATIONS = [
    ('drop-coverage',
     "    if missing:\n", "    if False:\n"),
    ('coverage-empty',
     "    missing = [p for p in sorted(baseline['values'])\n"
     "               if p not in report['values']]\n", "    missing = []\n"),
]

bad = 0
for name, old, new in MUTATIONS:
    if old not in orig:
        print('ANCHOR MISSING', name)
        sys.exit(1)
    io.open(P, 'w', encoding='utf-8', newline='').write(orig.replace(old, new, 1))
    proc = subprocess.run(
        [sys.executable, 'scripts/assert-relative-baseline-selftest.py'],
        capture_output=True, text=True)
    out = proc.stdout + proc.stderr
    red = proc.returncode != 0
    print('--- mutation %-14s rc=%d red=%s' % (name, proc.returncode, red))
    for line in out.splitlines():
        if line.startswith('FAIL') or line.startswith('SELFTEST:'):
            print('   ', line.strip()[:110])
    if not red:
        bad += 1
        print('    !! survived')

io.open(P, 'w', encoding='utf-8', newline='').write(orig)
after = hashlib.sha256(io.open(P, encoding='utf-8', newline='').read()
                       .encode('utf-8')).hexdigest()
proc = subprocess.run(
    [sys.executable, 'scripts/assert-relative-baseline-selftest.py'],
    capture_output=True, text=True)
print('restored sha256', after, 'identical' if after == orig_sha else 'DIFFERS')
print('green after restore rc=%d %s' % (proc.returncode,
                                        proc.stdout.strip().splitlines()[-1]))
sys.exit(1 if bad or after != orig_sha else 0)


import hashlib
import io
import subprocess
import sys

P = 'scripts/assert-floor-headroom.py'
orig = io.open(P, encoding='utf-8', newline='').read()
orig_sha = hashlib.sha256(orig.encode('utf-8')).hexdigest()
print('orig sha256', orig_sha)

MUTATIONS = [
    ('missing', '    missing = [p for p in advertised if p not in seen]\n',
     '    missing = []\n'),
    ('extra', '    extra = [p for p in seen if p not in advertised]\n',
     '    extra = []\n'),
]

failures = 0
for name, old, new in MUTATIONS:
    if old not in orig:
        print('ANCHOR MISSING for', name)
        sys.exit(1)
    io.open(P, 'w', encoding='utf-8', newline='').write(orig.replace(old, new, 1))
    proc = subprocess.run([sys.executable, 'scripts/assert-floor-headroom-selftest.py'],
                          capture_output=True, text=True)
    out = proc.stdout + proc.stderr
    red = proc.returncode != 0
    named = 'FAIL' in out
    print('--- mutation %-8s rc=%d red=%s' % (name, proc.returncode, red))
    for line in out.splitlines():
        if line.startswith('  FAIL') or line.startswith('SELFTEST:'):
            print('   ', line.strip())
    if not red:
        failures += 1
        print('    !! mutation survived: the test is fake')

io.open(P, 'w', encoding='utf-8', newline='').write(orig)
after_sha = hashlib.sha256(io.open(P, encoding='utf-8', newline='').read()
                           .encode('utf-8')).hexdigest()
print('restored sha256', after_sha, 'identical' if after_sha == orig_sha else 'DIFFERS')
proc = subprocess.run([sys.executable, 'scripts/assert-floor-headroom-selftest.py'],
                      capture_output=True, text=True)
print('green after restore rc=%d' % proc.returncode,
      proc.stdout.strip().splitlines()[-1] if proc.stdout.strip() else '')
sys.exit(1 if failures or after_sha != orig_sha else 0)


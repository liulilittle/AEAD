import io, os

ROOT = '/mnt/f/AEAD'
# For each script: does its ctest invocation risk leaving a PARTIAL record?
# -R / -N / --rerun-failed  -> PARTIAL risk
# plain full run             -> complete record
# runs in a scratch build dir (not a tracked tree) -> no risk
targets = [
    ('scripts/des_gate.sh', None),
    ('scripts/install-consume.sh', None),
    ('scripts/sp5-tls-gate.sh', None),
    ('scripts/test-async-usability.sh', None),
    ('scripts/test-tls-asio.sh', None),
    ('scripts/tls-legacy-gate.sh', None),
    ('scripts/build-wsl.sh', None),
]
for rel, _ in targets:
    p = os.path.join(ROOT, rel)
    s = io.open(p, encoding='utf-8', errors='replace').read()
    print('=== %s ===' % rel)
    # find the build dir variable
    for i, ln in enumerate(s.splitlines(), 1):
        if ('BUILD=' in ln or 'BUILD_DIR=' in ln or 'CONSUMER_BUILD=' in ln) and not ln.lstrip().startswith('#'):
            print('  %4d  %s' % (i, ln.strip()[:95]))
    print()


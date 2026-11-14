import io, os, re

ROOT = '/mnt/f/AEAD'
names = ['scripts/build-wsl.sh', 'scripts/check-cxx-matrix.sh',
         'scripts/check-cxx-overhead.sh', 'scripts/check-doc-snippets.sh',
         'scripts/perf-floor-gate.sh', 'scripts/calibrate-digest-ref.py']
for n in names:
    p = os.path.join(ROOT, n)
    if not os.path.exists(p):
        print('%-38s *** NOT FOUND ***' % n)
        continue
    txt = io.open(p, encoding='utf-8', errors='replace').read()
    flags = sorted(set(re.findall(r'--[a-z][a-z0-9-]+', txt)))
    print('%-38s %s' % (n, ' '.join(flags)[:140]))

print()
# Flags the docs use:
print('=== flags the docs use ===')
docs = ['docs/build.md', 'docs/perf-floor-gate.md']
for d in docs:
    s = io.open(os.path.join(ROOT, d), encoding='utf-8', errors='replace').read()
    used = sorted(set(re.findall(r'(?<![\w-])--(?:allow-known-gap|allow-missing-backend-report|suites|primitives|cpu|bench-runs|run|build-dir|clean|jobs|no-tests|sanitize|compiler|test-dir|output-on-failure)', s)))
    print('  %-30s %s' % (d, ' '.join(used)))


import io, re, glob
for f in ['scripts/tls12-interop.sh', 'scripts/tls13-interop.sh', 'scripts/tls12-resume-interop.sh']:
    s = io.open(f, encoding='utf-8', newline='').read().splitlines()
    print('=== %s ===' % f)
    for i, line in enumerate(s):
        if 'local rc=' in line:
            prev = s[i-1] if i > 0 else ''
            print('  %d: %s' % (i+1, line.strip()))
            print('      prev: %s' % prev.strip()[:95])
    print()


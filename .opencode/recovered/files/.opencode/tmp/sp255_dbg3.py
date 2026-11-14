import io, os, subprocess, sys

ROOT = '/mnt/f/AEAD'
G1 = os.path.join(ROOT, 'tests/digest/bench_digest.c')
orig = io.open(G1, encoding='utf-8', newline='').read()

# Remove ONLY the trailing-garbage check (*end != '\0') -- that is the check
# that actually rejects "65536x".  If the binary then accepts "65536x", the
# behavioural assertion is proven to be load-bearing.
mut = orig.replace(" || *end != '\\0'", "")
assert mut != orig, 'anchor not found'
print('changed bytes: %d' % (len(orig) - len(mut)))
io.open(G1, 'w', encoding='utf-8', newline='').write(mut)
try:
    r = subprocess.run(['cmake', '--build', os.path.join(ROOT, 'build/wsl-release-native'),
                        '--parallel', '16', '--target', 'bench_digest'],
                       capture_output=True, text=True, timeout=300)
    print('build rc=%d' % r.returncode)
    exe = os.path.join(ROOT, 'build/wsl-release-native/tests/digest/bench_digest')
    for args in [['65536x'], ['1024'], ['notanumber']]:
        rr = subprocess.run([exe] + args, capture_output=True, text=True, timeout=30)
        out = (rr.stdout + rr.stderr).strip().splitlines()
        print('  %-12s rc=%-3d %s' % (' '.join(args), rr.returncode, out[0][:60] if out else ''))
finally:
    io.open(G1, 'w', encoding='utf-8', newline='').write(orig)
    subprocess.run(['cmake', '--build', os.path.join(ROOT, 'build/wsl-release-native'),
                    '--parallel', '16', '--target', 'bench_digest'],
                   capture_output=True, text=True, timeout=300)
    print('restored + rebuilt')


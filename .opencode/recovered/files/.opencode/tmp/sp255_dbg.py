import io, os, subprocess, sys

ROOT = '/mnt/f/AEAD'
G1 = os.path.join(ROOT, 'tests/digest/bench_digest.c')
orig = io.open(G1, encoding='utf-8', newline='').read()

# Remove the guard from the real source, rebuild, and run the BINARY directly
# (bypassing the selftest's source-text assertion) to prove the behaviour
# actually regresses.
mut = orig.replace("end == argv[1] || ", "").replace("end == argv[2] || ", "")
assert mut != orig
io.open(G1, 'w', encoding='utf-8', newline='').write(mut)
try:
    r = subprocess.run(['cmake', '--build', os.path.join(ROOT, 'build/wsl-release-native'),
                        '--parallel', '16', '--target', 'bench_digest'],
                       capture_output=True, text=True, timeout=300)
    print('build rc=%d' % r.returncode)
    exe = os.path.join(ROOT, 'build/wsl-release-native/tests/digest/bench_digest')
    for args in [['notanumber'], ['-1'], ['65536x']]:
        rr = subprocess.run([exe] + args, capture_output=True, text=True, timeout=30)
        out = (rr.stdout + rr.stderr).strip().splitlines()
        print('  %-12s rc=%-3d %s' % (' '.join(args), rr.returncode, out[0][:60] if out else ''))
finally:
    io.open(G1, 'w', encoding='utf-8', newline='').write(orig)
    subprocess.run(['cmake', '--build', os.path.join(ROOT, 'build/wsl-release-native'),
                    '--parallel', '16', '--target', 'bench_digest'],
                   capture_output=True, text=True, timeout=300)
    print('restored + rebuilt')


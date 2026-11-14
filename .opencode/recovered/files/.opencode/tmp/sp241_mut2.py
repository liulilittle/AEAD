import io, os, subprocess, shutil, hashlib

ROOT = '/mnt/f/AEAD'
G = os.path.join(ROOT, '.opencode/tmp/bench_ratio.sh')
orig = io.open(G, encoding='utf-8', newline='').read()
shutil.copyfile(G, os.path.join(ROOT, '.opencode/tmp/sp241-ratio-orig2.sh'))

lines = []

def run(env_extra=None, timeout=280):
    env = dict(os.environ)
    if env_extra:
        env.update(env_extra)
    r = subprocess.run(['bash', G], capture_output=True, text=True,
                       cwd=ROOT, env=env, timeout=timeout)
    return r.returncode, (r.stdout + r.stderr)

rc, out = run()
lines.append('=== GREEN: default ===')
lines.append('  rc=%d' % rc)
lines.append('  ' + [l for l in out.splitlines() if 'Camellia' in l][0].strip()[:88])
assert rc == 0

# MUTANT A: delete the stale-binary cleanup -> a failed compile must not be
# masked by an old binary.
mut = orig.replace('rm -f "$OUT/p"\n', '')
assert mut != orig, 'anchor A not found'
io.open(G, 'w', encoding='utf-8', newline='').write(mut)
rc, out = run({'AEAD_RATIO_LIB': os.path.join(ROOT, 'build/does-not-exist/libaead.a')})
lines.append('=== MUTANT A: no stale-binary cleanup, missing library ===')
lines.append('  rc=%d (expect 1: stale binary would mask the failure)' % rc)
lines.append('  MISSING LIBRARY printed: %s' % ('MISSING LIBRARY' in out))
io.open(G, 'w', encoding='utf-8', newline='').write(orig)

# MUTANT B: delete the missing-library guard entirely.
mut = orig.replace(
    '[ -f "$LIB" ] || { echo "MISSING LIBRARY: $LIB (run scripts/build-wsl.sh release native)"; exit 1; }',
    ':')
assert mut != orig, 'anchor B not found'
io.open(G, 'w', encoding='utf-8', newline='').write(mut)
rc, out = run({'AEAD_RATIO_LIB': os.path.join(ROOT, 'build/does-not-exist/libaead.a')})
lines.append('=== MUTANT B: no missing-library guard ===')
lines.append('  rc=%d (expect 1)' % rc)
lines.append('  BUILD_FAIL printed: %s' % ('BUILD_FAIL' in out))
io.open(G, 'w', encoding='utf-8', newline='').write(orig)

# GREEN
rc, out = run()
lines.append('=== GREEN: restored ===')
lines.append('  rc=%d' % rc)
lines.append('  ' + hashlib.sha256(io.open(G, 'rb').read()).hexdigest())
lines.append('  ' + hashlib.sha256(io.open(os.path.join(ROOT, '.opencode/tmp/sp241-ratio-orig2.sh'), 'rb').read()).hexdigest())
io.open(os.path.join(ROOT, 'build/sp241-mutation.log'), 'w', encoding='utf-8', newline='').write('\n'.join(lines) + '\n')
print('\n'.join(lines))


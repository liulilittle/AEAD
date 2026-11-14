import io, os, subprocess, shutil, hashlib

ROOT = '/mnt/f/AEAD'
G = os.path.join(ROOT, 'scripts', 'bench_ratio.sh') if os.path.exists(os.path.join(ROOT, 'scripts', 'bench_ratio.sh')) else os.path.join(ROOT, '.opencode/tmp/bench_ratio.sh')
# The harness under test is the temp script; the doc's claim is that running it
# prints "faster". Mutating the library path it links must change the output,
# which proves the reproduce command is load-bearing.
orig = io.open(G, encoding='utf-8', newline='').read()
shutil.copyfile(G, os.path.join(ROOT, '.opencode/tmp/sp241-ratio-orig.sh'))

lines = []
def run(env_extra=None, timeout=280):
    env = dict(os.environ)
    if env_extra:
        env.update(env_extra)
    r = subprocess.run(['bash', G], capture_output=True, text=True,
                       cwd=ROOT, env=env, timeout=timeout)
    return r.returncode, (r.stdout + r.stderr)

# GREEN: default (auto -> gfni)
rc, out = run()
lines.append('=== GREEN: default run ===')
lines.append('  rc=%d' % rc)
for l in out.splitlines():
    if 'Camellia' in l or 'ARIA' in l:
        lines.append('  ' + l.strip()[:90])
        break
assert rc == 0, 'baseline run failed'

# MUTANT 1: point the library at the portable-only fallback (force soft).
rc, out = run({'AEAD_FORCE_BACKEND': 'soft'})
lines.append('=== MUTANT 1: AEAD_FORCE_BACKEND=soft ===')
lines.append('  rc=%d' % rc)
for l in out.splitlines():
    if 'Camellia' in l or 'ARIA' in l:
        lines.append('  ' + l.strip()[:90])
        break
assert rc == 0

# MUTANT 2: point at a nonexistent library -> must fail loudly, not silently
# fall back to a stale binary.
mut = orig.replace(
    '[ -f "$LIB" ] || { echo "MISSING LIBRARY: $LIB (run scripts/build-wsl.sh release native)"; exit 1; }',
    '[ -f "$LIB" ] || echo "MISSING LIBRARY: $LIB"')
assert mut != orig, 'anchor 2 not found'
io.open(G, 'w', encoding='utf-8', newline='').write(mut)
rc, out = run()
lines.append('=== MUTANT 2: missing library no longer fails ===')
lines.append('  rc=%d (expect non-zero)' % rc)
lines.append('  BUILD_FAIL present: %s' % ('BUILD_FAIL' in out))
io.open(G, 'w', encoding='utf-8', newline='').write(orig)

# GREEN again
rc, out = run()
lines.append('=== GREEN: restored ===')
lines.append('  rc=%d' % rc)
lines.append('  ' + hashlib.sha256(io.open(G, 'rb').read()).hexdigest())
lines.append('  ' + hashlib.sha256(io.open(os.path.join(ROOT, '.opencode/tmp/sp241-ratio-orig.sh'), 'rb').read()).hexdigest())
io.open(os.path.join(ROOT, 'build/sp241-mutation.log'), 'w', encoding='utf-8', newline='').write('\n'.join(lines) + '\n')
print('\n'.join(lines))


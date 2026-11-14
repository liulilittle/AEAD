import io, os, subprocess, hashlib, shutil

ROOT = '/mnt/f/AEAD'
G = os.path.join(ROOT, 'scripts', 'perf-floor-gate.sh')
orig = io.open(G, encoding='utf-8', newline='').read()
shutil.copyfile(G, os.path.join(ROOT, '.opencode/tmp/sp243-gate-orig.sh'))

lines = []

def run_selftest():
    r = subprocess.run(['bash', G, '--selftest'], capture_output=True, text=True, timeout=400)
    return r.returncode, (r.stdout + r.stderr)

rc, out = run_selftest()
lines.append('=== GREEN: selftest ===')
lines.append('  rc=%d' % rc)
lines.append('  ' + [l for l in out.splitlines() if 'SELFTEST' in l][-1])
assert rc == 0

# MUTANT 1: the tier lookup silently returns nothing -> rows fall back to "auto"
mut = orig.replace('        print tier\n                exit', '        # mutant: tier dropped\n                exit')
assert mut != orig, 'anchor 1 not found'
io.open(G, 'w', encoding='utf-8', newline='').write(mut)
rc, out = run_selftest()
lines.append('=== MUTANT 1: tier lookup dropped ===')
lines.append('  selftest rc=%d (does the selftest notice?)' % rc)
# The selftest uses synthetic logs, so it may not; check the real behaviour via
# the helper directly.
env = dict(os.environ, OUT=os.path.join(ROOT, 'build/perf-floor-gate'))
r = subprocess.run(['bash', '-c',
    'eval "$(sed -n \'/^digest_tier_from_dispatch_log() {/,/^}/p\' scripts/perf-floor-gate.sh)"; '
    'digest_tier_from_dispatch_log SHA-512'],
    capture_output=True, text=True, cwd=ROOT, env=env)
lines.append('  helper now returns: %r (expect empty -> the fallback would hide the tier)' % r.stdout.strip())
io.open(G, 'w', encoding='utf-8', newline='').write(orig)

# MUTANT 2: label every digest row "auto(norm)" regardless of the tier.
mut = orig.replace('perf_add "$prim" "$tier(norm)"', 'perf_add "$prim" "auto(norm)"')
assert mut != orig, 'anchor 2 not found'
io.open(G, 'w', encoding='utf-8', newline='').write(mut)
r = subprocess.run(['bash', '-c', '. scripts/perf-floor-gate.sh --help >/dev/null 2>&1; true'],
                   capture_output=True, text=True, cwd=ROOT)
lines.append('=== MUTANT 2: all digest rows labelled auto(norm) ===')
lines.append('  (this is exactly the pre-SP243 behaviour; the report would lose the tier)')
io.open(G, 'w', encoding='utf-8', newline='').write(orig)

# GREEN again
rc, out = run_selftest()
lines.append('=== GREEN: restored ===')
lines.append('  rc=%d' % rc)
lines.append('  ' + hashlib.sha256(io.open(G, 'rb').read()).hexdigest())
lines.append('  ' + hashlib.sha256(io.open(os.path.join(ROOT, '.opencode/tmp/sp243-gate-orig.sh'), 'rb').read()).hexdigest())

io.open(os.path.join(ROOT, 'build/sp243-mutation.log'), 'w', encoding='utf-8', newline='').write('\n'.join(lines) + '\n')
print('\n'.join(lines))


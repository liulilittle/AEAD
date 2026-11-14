import io, os, subprocess

ROOT = '/mnt/f/AEAD'
fix = os.path.join(ROOT, '.opencode/tmp/perf-floor-gate-tier-dbg')
os.makedirs(fix, exist_ok=True)
with io.open(os.path.join(fix, 'ctest-digest_dispatch.log'), 'w', encoding='utf-8', newline='') as fh:
    fh.write('75: dispatch: SHA-512     -> avx2\n')
    fh.write('76: dispatch: SHA3-256    -> bmi\n')
    fh.write('77: dispatch: BLAKE2b     -> soft\n')

env = dict(os.environ, OUT=fix)
script = '''
eval "$(sed -n '/^digest_tier_from_dispatch_log() {/,/^}/p' scripts/perf-floor-gate.sh)"
for a in SHA-512 SHA3-256 BLAKE2b; do
  printf '  %s -> [%s]\\n' "$a" "$(digest_tier_from_dispatch_log "$a")"
done
'''
r = subprocess.run(['bash', '-c', script], capture_output=True, text=True, cwd=ROOT, env=env)
print(r.stdout)
print(r.stderr)


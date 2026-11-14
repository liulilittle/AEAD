import io, os, subprocess

ROOT = '/mnt/f/AEAD'
G = os.path.join(ROOT, '.opencode/tmp/bench_ratio.sh')
OUT = os.path.join(ROOT, '.opencode/tmp/p10-ratio')

# Does the cleanup actually matter?  Put a valid binary in place, then make the
# library unreadable so the compile fails, and see whether the stale binary is
# run.  Without the cleanup the run would exit 0 and print numbers; with it the
# run must fail.
lines = []
p = os.path.join(OUT, 'p')
os.makedirs(OUT, exist_ok=True)
with open(p, 'w') as fh:
    fh.write('#!/bin/sh\necho "STALE BINARY RAN"\n')
os.chmod(p, 0o755)

# Make the compile fail by pointing at a directory instead of a file.
env = dict(os.environ)
env['AEAD_RATIO_LIB'] = os.path.join(ROOT, 'build')
r = subprocess.run(['bash', G], capture_output=True, text=True, cwd=ROOT, env=env, timeout=280)
lines.append('=== library path is a directory (compile must fail) ===')
lines.append('  rc=%d (expect 1)' % r.returncode)
lines.append('  stale binary ran: %s' % ('STALE BINARY RAN' in (r.stdout + r.stderr)))
lines.append('  BUILD_FAIL: %s' % ('BUILD_FAIL' in (r.stdout + r.stderr)))
io.open(os.path.join(ROOT, 'build/sp241-stale.log'), 'w', encoding='utf-8', newline='').write('\n'.join(lines) + '\n')
print('\n'.join(lines))


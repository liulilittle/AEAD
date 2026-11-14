#!/usr/bin/env python3
# SP250: selftest for the documented-command gate.  Builds a fixture tree with
# a README that references a missing script, a missing test dir and a missing
# target, and asserts the gate reports each.  Also asserts a commented-out
# command is ignored.
import io, os, shutil, subprocess, sys

ROOT = '/mnt/f/AEAD'
GATE = os.path.join(ROOT, 'scripts/check-doc-commands.py')


def run_gate(root=None):
    src = io.open(GATE, encoding='utf-8').read()
    if root:
        src = src.replace("ROOT = '/mnt/f/AEAD'", "ROOT = '%s'" % root)
    tmp = os.path.join(ROOT, '.opencode/tmp/doc-commands-gate.py')
    io.open(tmp, 'w', encoding='utf-8').write(src)
    r = subprocess.run([sys.executable, tmp], capture_output=True, text=True, timeout=120)
    return r.returncode, r.stdout + r.stderr


rc, out = run_gate()
print('=== real tree ===')
print('  rc=%d  %s' % (rc, out.strip().splitlines()[-1][:80]))
assert rc == 0, 'real tree must pass'

FIX = os.path.join(ROOT, '.opencode/tmp/doc-commands-fixture')
shutil.rmtree(FIX, ignore_errors=True)
os.makedirs(os.path.join(FIX, 'docs'))
os.makedirs(os.path.join(FIX, 'build/wsl-release-native'))

io.open(os.path.join(FIX, 'README.md'), 'w', encoding='utf-8').write(
    '# demo\n\n'
    '```sh\n'
    'bash scripts/does-not-exist.sh\n'
    'ctest --test-dir build/no-such-dir --output-on-failure\n'
    'cmake --build build/wsl-release-native --target no_such_target\n'
    '# bash scripts/commented-out.sh\n'
    '```\n')
# a minimal build.ninja so the target check has something to compare against
io.open(os.path.join(FIX, 'build/wsl-release-native/build.ninja'), 'w',
         encoding='utf-8').write('build bench_real:phony\n')

rc, out = run_gate(FIX)
print('=== drift fixture ===')
print('  rc=%d' % rc)
for l in out.strip().splitlines():
    print('  ' + l[:95])
assert rc == 1, 'drift fixture must fail'
assert 'does-not-exist.sh' in out, 'missing script must be named'
assert 'no-such-dir' in out, 'missing test dir must be named'
assert 'no_such_target' in out, 'missing target must be named'
assert 'commented-out.sh' not in out, 'commented-out command must be ignored'

print()
print('SELFTEST: PASS')


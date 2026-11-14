#!/usr/bin/env python3
# SP251: selftest for the documented-argument gate.  Builds a fixture with a
# script whose dispatcher rejects a documented argument, and asserts the gate
# names it.  Also asserts a value flag (--compiler clang) does NOT consume
# 'clang' as a rejected argument.
import io, os, shutil, subprocess, sys

ROOT = '/mnt/f/AEAD'
GATE = os.path.join(ROOT, 'scripts/check-doc-args.py')


def run_gate(root=None):
    src = io.open(GATE, encoding='utf-8').read()
    if root:
        src = src.replace("ROOT = '/mnt/f/AEAD'", "ROOT = '%s'" % root)
    tmp = os.path.join(ROOT, '.opencode/tmp/doc-args-gate.py')
    io.open(tmp, 'w', encoding='utf-8').write(src)
    r = subprocess.run([sys.executable, tmp], capture_output=True, text=True, timeout=120)
    return r.returncode, r.stdout + r.stderr


rc, out = run_gate()
print('=== real tree ===')
print('  rc=%d  %s' % (rc, out.strip().splitlines()[-1][:80]))
assert rc == 0, 'real tree must pass'

FIX = os.path.join(ROOT, '.opencode/tmp/doc-args-fixture')
shutil.rmtree(FIX, ignore_errors=True)
os.makedirs(os.path.join(FIX, 'scripts'))
os.makedirs(os.path.join(FIX, 'docs'))

SCRIPT = '''#!/usr/bin/env bash
set -euo pipefail
MODE="release"
while [ $# -gt 0 ]; do
    case "$1" in
        debug|release) MODE="$1" ;;
        --compiler) shift; COMPILER="${1:-}" ;;
        --compiler=*) COMPILER="${1#*=}" ;;
        -h|--help) exit 0 ;;
        *) echo "error: unknown argument '$1'" >&2; exit 1 ;;
    esac
    shift
done
'''
io.open(os.path.join(FIX, 'scripts/demo.sh'), 'w', encoding='utf-8').write(SCRIPT)

io.open(os.path.join(FIX, 'README.md'), 'w', encoding='utf-8').write(
    '# demo\n\n```sh\n'
    'bash scripts/demo.sh release\n'
    'bash scripts/demo.sh release --compiler clang\n'
    'bash scripts/demo.sh --bogus-flag\n'
    '```\n')

rc, out = run_gate(FIX)
print('=== drift fixture ===')
print('  rc=%d' % rc)
for l in out.strip().splitlines():
    print('  ' + l[:95])
assert rc == 1, 'drift fixture must fail'
assert '--bogus-flag' in out, 'rejected flag must be named'
assert 'clang' not in out, 'value of --compiler must not be reported'

print()
print('SELFTEST: PASS')


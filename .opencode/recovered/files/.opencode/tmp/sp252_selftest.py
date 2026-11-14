#!/usr/bin/env python3
# SP252: selftest for the value gate.
import io, os, shutil, subprocess, sys

ROOT = '/mnt/f/AEAD'
GATE = os.path.join(ROOT, 'scripts/check-doc-values.py')


def run_gate(root=None):
    src = io.open(GATE, encoding='utf-8').read()
    if root:
        src = src.replace("ROOT = '/mnt/f/AEAD'", "ROOT = '%s'" % root)
    tmp = os.path.join(ROOT, '.opencode/tmp/doc-values-gate.py')
    io.open(tmp, 'w', encoding='utf-8').write(src)
    r = subprocess.run([sys.executable, tmp], capture_output=True, text=True, timeout=120)
    return r.returncode, r.stdout + r.stderr


rc, out = run_gate()
print('=== real tree ===')
print('  rc=%d  %s' % (rc, out.strip().splitlines()[-1][:80]))
assert rc == 0, 'real tree must pass'

FIX = os.path.join(ROOT, '.opencode/tmp/doc-values-fixture')
shutil.rmtree(FIX, ignore_errors=True)
os.makedirs(os.path.join(FIX, 'scripts'))
os.makedirs(os.path.join(FIX, 'docs'))

SCRIPT = '''#!/usr/bin/env bash
set -euo pipefail
COMPILER="gcc"
JOBS=""
while [ $# -gt 0 ]; do
    case "$1" in
        --compiler) shift; COMPILER="${1:-}" ;;
        --compiler=*) COMPILER="${1#*=}" ;;
        --jobs) shift; JOBS="${1:-}" ;;
        -h|--help) exit 0 ;;
        *) echo "error: unknown argument '$1'" >&2; exit 1 ;;
    esac
    shift
done
case "${COMPILER}" in gcc|clang) ;; *) echo "bad compiler" >&2; exit 2 ;; esac
'''
io.open(os.path.join(FIX, 'scripts/demo.sh'), 'w', encoding='utf-8').write(SCRIPT)

# A legal value, an illegal enum value, and an inline --flag=value form.
io.open(os.path.join(FIX, 'README.md'), 'w', encoding='utf-8').write(
    '# demo\n\n```sh\n'
    'bash scripts/demo.sh --compiler clang\n'
    'bash scripts/demo.sh --compiler bogus\n'
    'bash scripts/demo.sh --compiler=gcc\n'
    '```\n')

rc, out = run_gate(FIX)
print('=== drift fixture ===')
print('  rc=%d' % rc)
for l in out.strip().splitlines():
    print('  ' + l[:95])
assert rc == 1, 'drift fixture must fail'
assert 'bogus' in out, 'illegal enum value must be named'
assert 'clang' not in out, 'legal value must not be reported'
assert 'gcc' not in out, 'inline legal value must not be reported'

print()
print('SELFTEST: PASS')


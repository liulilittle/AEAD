#!/usr/bin/env python3
# SP259: selftest for the inlined-macro value gate.
#
# Builds a fixture docs/api with a header and a doc, then asserts:
#   - a matching value passes;
#   - a differing value fails and names the macro;
#   - a macro the header does not define is skipped (not a value drift).
import io, os, shutil, subprocess, sys

ROOT = '/mnt/f/AEAD'
GATE = os.path.join(ROOT, 'scripts/check-doc-macro-values.py')

FIX = os.path.join(ROOT, '.opencode/tmp/doc-macro-fixture')
shutil.rmtree(FIX, ignore_errors=True)
os.makedirs(os.path.join(FIX, 'docs/api'))
os.makedirs(os.path.join(FIX, 'include/aead'))


def write(header_macros, doc_defines):
    io.open(os.path.join(FIX, 'include/aead/aead_demo.h'), 'w',
            encoding='utf-8').write(header_macros)
    io.open(os.path.join(FIX, 'docs/api/aead_demo.en.md'), 'w',
            encoding='utf-8').write(doc_defines)


def run_gate():
    src = io.open(GATE, encoding='utf-8').read()
    src = src.replace("ROOT = '/mnt/f/AEAD'", "ROOT = '%s'" % FIX)
    tmp = os.path.join(FIX, 'gate.py')
    io.open(tmp, 'w', encoding='utf-8').write(src)
    r = subprocess.run([sys.executable, tmp], capture_output=True, text=True, timeout=60)
    return r.returncode, r.stdout + r.stderr


HDR = '#define AEAD_DEMO_A 1u\n#define AEAD_DEMO_B 2u\n'

print('=== matching values pass ===')
write(HDR, '# demo\n\n```c\n#define AEAD_DEMO_A 1u\n#define AEAD_DEMO_B 2u\n```\n')
rc, out = run_gate()
print('  rc=%d  %s' % (rc, out.strip().splitlines()[-1][:70]))
assert rc == 0, out

print('=== differing value fails and names the macro ===')
write(HDR, '# demo\n\n```c\n#define AEAD_DEMO_A 9u\n```\n')
rc, out = run_gate()
print('  rc=%d' % rc)
for l in out.strip().splitlines():
    print('    ' + l[:80])
assert rc == 1, 'a differing value must fail'
assert 'AEAD_DEMO_A' in out, 'the macro must be named'

print('=== a macro the header does not define is skipped ===')
write(HDR, '# demo\n\n```c\n#define AEAD_DEMO_UNKNOWN 5u\n```\n')
rc, out = run_gate()
print('  rc=%d  %s' % (rc, out.strip().splitlines()[-1][:70]))
assert rc == 0, 'an unknown macro is not a value drift'

print('=== comment differences are ignored ===')
write('#define AEAD_DEMO_A 1u /* one */\n',
      '# demo\n\n```c\n#define AEAD_DEMO_A 1u\n```\n')
rc, out = run_gate()
print('  rc=%d  %s' % (rc, out.strip().splitlines()[-1][:70]))
assert rc == 0, 'comment differences must be ignored'

print()
print('SELFTEST: PASS')


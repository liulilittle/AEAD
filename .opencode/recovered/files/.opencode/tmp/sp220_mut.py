import io
import os
import shutil
import subprocess
import sys

P = 'scripts/check-doc-snippets.sh'
BASE = '.opencode/backups/check-doc-snippets.sh.sp220-final'
shutil.copy2(P, BASE)
print('final baseline saved')

orig = io.open(P, encoding='utf-8', newline='').read()


def run(cmd, timeout=560):
    return subprocess.run(cmd, capture_output=True, text=True, timeout=timeout)


def doc_test(tree):
    return run(['ctest', '-R', 'doc_snippets', '--output-on-failure'], timeout=560) \
        if False else run(['bash', '-c',
                           'cd %s && ctest -R doc_snippets --output-on-failure' % tree])


CASES = [
    ('no-sanitizer-inheritance',
     '                   ${SAN_FLAGS[@]+"${SAN_FLAGS[@]}"} "${LIB}" \\\n                   -o "${out}" 2>"${OUT_DIR}/${name}.err"; then',
     '                   "${LIB}" -o "${out}" 2>"${OUT_DIR}/${name}.err"; then'),
]

bad = 0
for name, old, new in CASES:
    if old not in orig:
        print('ANCHOR MISSING', name)
        bad += 1
        continue
    io.open(P, 'w', encoding='utf-8', newline='').write(orig.replace(old, new, 1))
    r = doc_test('build-c0-san')
    if r.returncode == 0:
        print('SURVIVED %-28s <-- sanitizer inheritance is not load bearing' % name)
        bad += 1
    else:
        tail = [l for l in (r.stdout + r.stderr).splitlines() if 'Failed' in l or 'undefined reference' in l]
        print('RED      %-28s %s' % (name, tail[0][:100] if tail else 'rc=%d' % r.returncode))
    io.open(P, 'w', encoding='utf-8', newline='').write(orig)

print('--- green after restore')
r = doc_test('build-c0-san')
print('san tree doc_snippets rc=%d' % r.returncode)
if r.returncode != 0:
    bad += 1
r = doc_test('build-deliver')
print('release tree doc_snippets rc=%d' % r.returncode)
if r.returncode != 0:
    bad += 1

restored = io.open(P, encoding='utf-8', newline='').read()
print('baseline identical:', restored == orig)
if restored != orig:
    bad += 1
print('MUTATION RESULT: %s' % ('PASS' if bad == 0 else 'FAIL (%d)' % bad))
sys.exit(bad)


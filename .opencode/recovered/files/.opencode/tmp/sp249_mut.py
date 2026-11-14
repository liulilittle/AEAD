import io, os, subprocess, sys

ROOT = '/mnt/f/AEAD'
G = os.path.join(ROOT, 'scripts/check-doc-pair-consistency.py')
orig = io.open(G, encoding='utf-8', newline='').read()

# MUTANT: the docs/ directory is dropped from the scan (back to docs/api only).
mut = orig.replace("    dirs = [os.path.join(ROOT, 'docs/api'), os.path.join(ROOT, 'docs')]",
                   "    dirs = [os.path.join(ROOT, 'docs/api')]")
assert mut != orig, 'anchor not found'
io.open(G, 'w', encoding='utf-8', newline='').write(mut)
try:
    r = subprocess.run([sys.executable, os.path.join(ROOT, '.opencode/tmp/sp248_selftest.py')],
                       capture_output=True, text=True, timeout=120)
    print('=== MUTANT: docs/ directory dropped ===')
    print('  selftest rc=%d' % r.returncode)
    tail = (r.stdout + r.stderr).strip().splitlines()[-3:]
    for l in tail:
        print('  ' + l[:95])
    if r.returncode == 0:
        print('  *** SELFTEST DID NOT CATCH ***')
finally:
    io.open(G, 'w', encoding='utf-8', newline='').write(orig)
print('  restored')


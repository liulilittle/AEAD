import io, os, subprocess, sys

ROOT = '/mnt/f/AEAD'
G = os.path.join(ROOT, 'scripts/check-doc-enums.py')
orig = io.open(G, encoding='utf-8', newline='').read()
mut = orig.replace("            if name not in hdr:\n", "            if False:\n")
assert mut != orig
io.open(G, 'w', encoding='utf-8', newline='').write(mut)
r = subprocess.run([sys.executable, os.path.join(ROOT, '.opencode/tmp/sp263_selftest.py')],
                   capture_output=True, text=True, timeout=120)
io.open(G, 'w', encoding='utf-8', newline='').write(orig)
print('rc=%d' % r.returncode)
print('--- last 25 lines ---')
for l in (r.stdout + r.stderr).strip().splitlines()[-25:]:
    print(l[:110])


import io, os, subprocess, sys
ROOT = '/mnt/f/AEAD'
G = os.path.join(ROOT, 'scripts/check-doc-args.py')
orig = io.open(G, encoding='utf-8', newline='').read()
mut = orig.replace("            if a in disp['value_flags']:\n                i += 2",
                   "            if False and a in disp['value_flags']:\n                i += 2")
io.open(G, 'w', encoding='utf-8', newline='').write(mut)
try:
    r = subprocess.run([sys.executable, os.path.join(ROOT, '.opencode/tmp/sp251_selftest.py')],
                       capture_output=True, text=True, timeout=120)
    print('selftest rc=%d' % r.returncode)
    print(r.stdout)
    print(r.stderr[-500:])
finally:
    io.open(G, 'w', encoding='utf-8', newline='').write(orig)


import io, os, re
ROOT = '/mnt/f/AEAD'
files = ['scripts/aead-mutation.sh', 'scripts/digest-mutation.sh',
         'scripts/gen-vectors.sh', 'scripts/oracle-diff.sh',
         'scripts/qemu-matrix.sh', 'scripts/qemu-smoke.sh',
         'scripts/ssl3-interop.sh', 'scripts/tls12-resume-interop.sh']
for rel in files:
    p = os.path.join(ROOT, rel)
    s = io.open(p, encoding='utf-8', errors='replace').read()
    lines = s.splitlines()
    defs = []
    for i, l in enumerate(lines[:70], 1):
        if re.search(r'^(ROOT|ROOT_DIR|SCRIPT_DIR|HERE)=', l):
            defs.append((i, l.strip()[:90]))
    print('%-38s %s' % (rel, defs))


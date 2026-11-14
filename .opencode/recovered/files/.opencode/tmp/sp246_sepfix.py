import io, os, glob

# The marker's excluded= line must be SPACE-SEPARATED; `printf '%s' $missing`
# concatenates.  Fix in all three gates (and keep the coverage gate's parser,
# which splits on whitespace).
ROOT = '/mnt/f/AEAD'
files = ['scripts/sp5-tls-gate.sh', 'scripts/tls-legacy-gate.sh',
         'scripts/test-async-usability.sh']
for fn in files:
    p = os.path.join(ROOT, fn)
    s = io.open(p, encoding='utf-8', newline='').read()
    old = """        printf 'excluded=%s\\n' "$(printf '%s' $missing)\""""
    new = """        printf 'excluded=%s\\n' "$(printf '%s ' $missing)\""""
    if old in s:
        s = s.replace(old, new, 1)
        io.open(p, 'w', encoding='utf-8', newline='').write(s)
        print('%s: separator fixed' % fn)
    else:
        print('%s: anchor not found' % fn)


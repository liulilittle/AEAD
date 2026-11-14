import io, os, re
ROOT = '/mnt/f/AEAD'
# All test names across every build tree's CTestTestfile.cmake.
names = set()
for dirpath, dirnames, filenames in os.walk(os.path.join(ROOT, 'build')):
    for fn in filenames:
        if fn != 'CTestTestfile.cmake':
            continue
        p = os.path.join(dirpath, fn)
        try:
            s = io.open(p, encoding='utf-8', errors='replace').read()
        except Exception:
            continue
        for m in re.finditer(r'add_test\(([a-z0-9_]+)', s):
            names.add(m.group(1))
cands = sorted(n for n in names if 'openssl' in n or 'diff' in n)
print('tests with openssl/diff in the name: %d' % len(cands))
for n in cands:
    print('  ' + n)


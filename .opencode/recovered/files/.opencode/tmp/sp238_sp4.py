import io, os, re, glob
ROOT = '/mnt/f/AEAD'
trees = []
for cache in glob.glob(os.path.join(ROOT, 'build*', 'CMakeCache.txt')):
    s = io.open(cache, encoding='utf-8', errors='replace').read()
    if 'AEAD_SP4_ANY:BOOL=ON' in s:
        trees.append(os.path.dirname(cache))
print('trees with AEAD_SP4_ANY=ON: %d' % len(trees))
for t in trees:
    rel = os.path.relpath(t, ROOT)
    ct = os.path.join(t, 'tests', 'sp4', 'CTestTestfile.cmake')
    names = []
    if os.path.exists(ct):
        s = io.open(ct, encoding='utf-8', errors='replace').read()
        names = re.findall(r'add_test\(([A-Za-z0-9_]+)', s)
    # LastTest record?
    lt = os.path.join(t, 'Testing', 'Temporary', 'LastTest.log')
    rec = []
    if os.path.exists(lt):
        s = io.open(lt, encoding='utf-8', errors='replace').read()
        rec = re.findall(r'\d+/\d+ Test:\s*([A-Za-z0-9_]+)', s)
    sp4rec = [r for r in rec if r.startswith('sp4')]
    print('  %-34s registered=%s recorded_sp4=%s' % (rel, names, sp4rec))


import io, os, re, glob
ROOT = '/mnt/f/AEAD'
archs = ['RISCV64', 'PPC64LE', 'S390X', 'MIPS64', 'LOONGARCH64']
for cache in sorted(glob.glob(os.path.join(ROOT, 'build*', 'CMakeCache.txt'))):
    s = io.open(cache, encoding='utf-8', errors='replace').read()
    hits = [a for a in archs if ('AEAD_ARCH_%s:BOOL=ON' % a) in s]
    if not hits:
        continue
    t = os.path.dirname(cache)
    rel = os.path.relpath(t, ROOT)
    ct = os.path.join(t, 'tests', 'sp4', 'CTestTestfile.cmake')
    names = []
    if os.path.exists(ct):
        cs = io.open(ct, encoding='utf-8', errors='replace').read()
        names = re.findall(r'add_test\(([A-Za-z0-9_]+)', cs)
    lt = os.path.join(t, 'Testing', 'Temporary', 'LastTest.log')
    sp4rec = []
    if os.path.exists(lt):
        ls = io.open(lt, encoding='utf-8', errors='replace').read()
        sp4rec = [r for r in re.findall(r'\d+/\d+ Test:\s*([A-Za-z0-9_]+)', ls)
                  if r.startswith('sp4')]
    print('%-30s arch=%-16s registered=%s recorded=%s' % (rel, ','.join(hits), names, sp4rec))


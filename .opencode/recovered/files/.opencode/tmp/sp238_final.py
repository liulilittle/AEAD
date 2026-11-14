import io, os, re, glob

ROOT = '/mnt/f/AEAD'
trees = sorted(d for d in glob.glob(os.path.join(ROOT, 'build*')) if os.path.isdir(d))

# ELF test executables, mapped to their ctest name (which may differ).
bins = {}
for t in trees:
    for dirpath, dirnames, filenames in os.walk(t):
        if 'CMakeFiles' in dirpath:
            continue
        for fn in filenames:
            if not fn.startswith('test_'):
                continue
            p = os.path.join(dirpath, fn)
            try:
                with open(p, 'rb') as fh:
                    if fh.read(4) != b'\x7fELF' or not os.access(p, os.X_OK):
                        continue
            except Exception:
                continue
            bins.setdefault(fn, []).append(os.path.relpath(t, ROOT))

# Recorded test names + ctest-registered names (the mapping source).
recorded = set()
registered = set()
for t in trees:
    lt = os.path.join(t, 'Testing', 'Temporary', 'LastTest.log')
    if os.path.exists(lt):
        s = io.open(lt, encoding='utf-8', errors='replace').read()
        for m in re.finditer(r'\d+/\d+ Test:\s*([A-Za-z0-9_]+)', s):
            recorded.add(m.group(1))
    for ct in glob.glob(os.path.join(t, 'tests', '**', 'CTestTestfile.cmake'),
                        recursive=True):
        s = io.open(ct, encoding='utf-8', errors='replace').read()
        for m in re.finditer(r'add_test\(\s*"?([A-Za-z0-9_]+)"?\s', s):
            registered.add(m.group(1))

# A binary is "covered" if its own name, its name minus test_, or any ctest
# name that points at its path is recorded.
def covered(b):
    stem = b[len('test_'):] if b.startswith('test_') else b
    if stem in recorded or b in recorded:
        return True
    # ctest name recorded that resolves to this binary name
    for r in recorded:
        if r == stem or r == b:
            return True
    return False

uncov = sorted(b for b in bins if not covered(b))
print('ELF test binaries: %d' % len(bins))
print('unaccounted (not recorded under any of its names): %d' % len(uncov))
for b in uncov:
    print('   %-34s trees=%s' % (b, ','.join(bins[b][:2])))
print()
print('registered ctest names: %d | recorded names: %d' % (len(registered), len(recorded)))
neverreg = sorted(n for n in registered if n not in recorded)
print('registered ctest names never recorded: %d' % len(neverreg))
for n in neverreg:
    print('   %s' % n)


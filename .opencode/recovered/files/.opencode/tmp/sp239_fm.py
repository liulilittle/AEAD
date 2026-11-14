import io, os, glob
ROOT = '/mnt/f/AEAD'
fm = os.path.join(ROOT, 'scripts', 'floor-model')
print('=== scripts/floor-model/ ===')
for p in sorted(glob.glob(os.path.join(fm, '*'))):
    print('  %-40s %d bytes' % (os.path.basename(p), os.path.getsize(p)))
print()
# Which are referenced by the gate?
gate = io.open(os.path.join(ROOT, 'scripts', 'perf-floor-gate.sh'),
               encoding='utf-8', errors='replace').read()
refs = sorted(set(x for x in
    [os.path.basename(p) for p in glob.glob(os.path.join(fm, '*'))]
    if x in gate))
print('referenced by perf-floor-gate.sh: %s' % (refs or 'NONE'))
print()
# floor-model CTest test names
ct = os.path.join(ROOT, 'build', 'wsl-release-native', 'tests', 'CTestTestfile.cmake')
print('=== floor model ctest entries ===')
for ct in glob.glob(os.path.join(ROOT, 'build*', 'tests', '**', 'CTestTestfile.cmake'),
                    recursive=True):
    s = io.open(ct, encoding='utf-8', errors='replace').read()
    for line in s.splitlines():
        if 'floor_model' in line and 'add_test' in line:
            print('  %s: %s' % (os.path.relpath(ct, ROOT), line.strip()[:100]))
            break


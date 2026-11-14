import io, os, glob

ROOT = '/mnt/f/AEAD'
# Source files under scripts/probes and bench that build executables.
srcs = sorted(glob.glob(os.path.join(ROOT, 'scripts', 'probes', '*'))
              + glob.glob(os.path.join(ROOT, 'bench', '*.c'))
              + glob.glob(os.path.join(ROOT, 'bench', '*.cpp')))
print('=== scripts/probes + bench sources: %d' % len(srcs))
for p in srcs:
    print('  %s' % os.path.relpath(p, ROOT))

# Built executables in the trees that are NOT test_* and NOT libs.
bins = {}
for t in sorted(glob.glob(os.path.join(ROOT, 'build*'))):
    if not os.path.isdir(t):
        continue
    for dirpath, dirnames, filenames in os.walk(t):
        if 'CMakeFiles' in dirpath:
            continue
        for fn in filenames:
            p = os.path.join(dirpath, fn)
            try:
                with open(p, 'rb') as fh:
                    if fh.read(4) != b'\x7fELF' or not os.access(p, os.X_OK):
                        continue
            except Exception:
                continue
            if fn.startswith('test_') or fn.startswith('lib'):
                continue
            bins.setdefault(fn, []).append(os.path.relpath(t, ROOT))
print()
print('=== non-test ELF executables in trees: %d' % len(bins))
for fn in sorted(bins):
    print('  %-30s trees=%s' % (fn, ','.join(bins[fn][:2])))


import io, os, glob, re

ROOT = '/mnt/f/AEAD'
# Categorise every non-test ELF executable: which are build products with a
# producer, and which have no obvious producer?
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

# Which names look like our own throwaway probes (sp###_*, *_probe, etc.)?
pat_probe = re.compile(r'^(sp\d+_|.*_probe|probe[-_]|.*_probe$)')
probes = sorted(b for b in bins if pat_probe.match(b))
others = sorted(b for b in bins if not pat_probe.match(b))
print('non-test ELF executables: %d' % len(bins))
print('  own SP/probe artifacts: %d' % len(probes))
print('  other: %d' % len(others))
print()
print('=== other (produced by CMake targets) ===')
for b in others:
    print('  %-30s %s' % (b, ','.join(bins[b][:2])))


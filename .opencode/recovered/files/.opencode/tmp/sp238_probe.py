import io, os, glob
ROOT = '/mnt/f/AEAD'
print('=== registered-name probes ===')
for pat in ['consumer_c', 'consumer_cxx', 'digest_gate_', 'digest_kat_']:
    hits = []
    for p in glob.glob(os.path.join(ROOT, 'tests', '**', 'CMakeLists.txt'), recursive=True):
        s = io.open(p, encoding='utf-8', errors='replace').read()
        for i, line in enumerate(s.splitlines(), 1):
            if pat in line and ('add_test' in line or 'aead_add_test' in line
                                or 'add_executable' in line):
                hits.append('%s:%d: %s' % (os.path.relpath(p, ROOT), i, line.strip()[:100]))
    print('%s -> %s' % (pat, hits[:3]))

print()
print('=== binary locations ===')
for name in ['test_aead_net', 'test_easy', 'test_pq_slhdsa_be']:
    found = []
    for t in sorted(glob.glob(os.path.join(ROOT, 'build*'))):
        for dirpath, dirnames, filenames in os.walk(t):
            if 'CMakeFiles' in dirpath:
                continue
            if name in filenames:
                found.append(os.path.relpath(os.path.join(dirpath, name), ROOT))
    print('%s -> %d: %s' % (name, len(found), found[:4]))


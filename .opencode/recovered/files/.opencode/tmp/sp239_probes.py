import io, os, glob, re

ROOT = '/mnt/f/AEAD'
probes = sorted(glob.glob(os.path.join(ROOT, 'scripts', 'probes', '*.c')))
print('=== scripts/probes/*.c : %d' % len(probes))
for p in probes:
    s = io.open(p, encoding='utf-8', errors='replace').read()
    # Extract the documented build line from the header comment.
    build = ''
    for line in s.splitlines()[:60]:
        if 'gcc' in line or 'cc ' in line:
            build = line.strip()
            break
    print('  %-40s %s' % (os.path.basename(p), build[:110]))

# Are they referenced by any script/Makefile/CMake?
print()
corpus = []
for base in ('scripts', 'tests', 'bench', 'CMakeLists.txt', 'docs'):
    for dirpath, dirnames, filenames in os.walk(os.path.join(ROOT, base)):
        dirnames[:] = [d for d in dirnames if d != '__pycache__']
        for fn in filenames:
            p2 = os.path.join(dirpath, fn)
            try:
                corpus.append((os.path.relpath(p2, ROOT),
                               io.open(p2, encoding='utf-8', errors='replace').read()))
            except Exception:
                pass
for p in probes:
    name = os.path.basename(p)
    stem = name[:-2]
    hits = [(r, i) for r, c in corpus
            for i, line in enumerate(c.splitlines(), 1)
            if (name in line or stem in line) and r != os.path.relpath(p, ROOT)]
    print('%-40s refs=%d %s' % (name, len(hits), hits[:3]))


import io, os, re, glob

ROOT = '/mnt/f/AEAD'
# Every tree directory at the repo root (build, build-*, build_*).
trees = sorted(d for d in glob.glob(os.path.join(ROOT, 'build*'))
               if os.path.isdir(d))

# 1. Registered tests from the source tree.
registered = set()
for dirpath, dirnames, filenames in os.walk(os.path.join(ROOT, 'tests')):
    for fn in filenames:
        if fn != 'CMakeLists.txt':
            continue
        s = io.open(os.path.join(dirpath, fn), encoding='utf-8', errors='replace').read()
        for m in re.finditer(r'aead_add_test\(\s*([A-Za-z0-9_]+)', s):
            registered.add(m.group(1))
        for m in re.finditer(r'add_test\(NAME\s+([A-Za-z0-9_]+)', s):
            registered.add(m.group(1))

# 2. Test binaries anywhere in any tree.
bins = {}
for t in trees:
    for dirpath, dirnames, filenames in os.walk(t):
        for fn in filenames:
            if fn.startswith('test_') and not fn.endswith(('.c', '.o', '.obj', '.py', '.h', '.inc')):
                bins.setdefault(fn, []).append(os.path.relpath(dirpath, t))

# 3. Recorded tests from every tree's LastTest.log.
recorded = {}
for t in trees:
    lt = os.path.join(t, 'Testing', 'Temporary', 'LastTest.log')
    if not os.path.exists(lt):
        continue
    try:
        s = io.open(lt, encoding='utf-8', errors='replace').read()
    except Exception:
        continue
    for m in re.finditer(r'\d+/\d+ Test:\s*([A-Za-z0-9_]+)', s):
        recorded.setdefault(m.group(1), []).append(os.path.relpath(t, ROOT))

print('trees: %d | registered tests: %d | test binaries: %d | recorded tests: %d'
      % (len(trees), len(registered), len(bins), len(recorded)))

# Registered tests with NO record anywhere.
never = sorted(n for n in registered if n not in recorded)
print('registered but never recorded: %d' % len(never))
for n in never:
    print('   %s' % n)

# Binaries with no corresponding record.
bnever = sorted(b for b in bins if b[len('test_'):] not in recorded)
print('test binaries never recorded: %d' % len(bnever))
for b in bnever[:30]:
    print('   %-40s (%d tree(s))' % (b, len(bins[b])))


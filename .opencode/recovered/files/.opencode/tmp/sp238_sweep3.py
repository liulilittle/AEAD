import io, os, re, glob

ROOT = '/mnt/f/AEAD'
trees = sorted(d for d in glob.glob(os.path.join(ROOT, 'build*')) if os.path.isdir(d))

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

# ELF executables only.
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
                    if fh.read(4) != b'\x7fELF':
                        continue
                if not os.access(p, os.X_OK):
                    continue
            except Exception:
                continue
            bins.setdefault(fn, []).append(os.path.relpath(t, ROOT))

recorded = set()
for t in trees:
    lt = os.path.join(t, 'Testing', 'Temporary', 'LastTest.log')
    if not os.path.exists(lt):
        continue
    try:
        s = io.open(lt, encoding='utf-8', errors='replace').read()
    except Exception:
        continue
    for m in re.finditer(r'\d+/\d+ Test:\s*([A-Za-z0-9_]+)', s):
        recorded.add(m.group(1))

print('trees: %d | registered: %d | ELF test binaries: %d | recorded: %d'
      % (len(trees), len(registered), len(bins), len(recorded)))

never = sorted(n for n in registered if n not in recorded)
print('registered but never recorded: %d' % len(never))
for n in never:
    print('   %s' % n)

bnever = sorted(b for b in bins if b[len('test_'):] not in recorded)
print('ELF test binaries never recorded: %d' % len(bnever))
for b in bnever:
    print('   %-38s trees=%s' % (b, ','.join(bins[b][:3])))


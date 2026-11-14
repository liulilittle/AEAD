import io, os, re

ROOT = '/mnt/f/AEAD'
# 1. Which tests does the source tree register?  Parse tests/**/CMakeLists.txt
#    for aead_add_test(<name> <source>) and add_test(...).
registered = set()
for dirpath, dirnames, filenames in os.walk(os.path.join(ROOT, 'tests')):
    for fn in filenames:
        if fn != 'CMakeLists.txt':
            continue
        p = os.path.join(dirpath, fn)
        s = io.open(p, encoding='utf-8', errors='replace').read()
        for m in re.finditer(r'aead_add_test\(\s*([A-Za-z0-9_]+)', s):
            registered.add(m.group(1))
print('registered tests in tests/**/CMakeLists.txt: %d' % len(registered))

# 2. Which test binaries exist in the build trees, and which have a LastTest
#    record of having been executed?
bin_names = set()
for dirpath, dirnames, filenames in os.walk(os.path.join(ROOT, 'build')):
    for fn in filenames:
        if fn.startswith('test_') and not fn.endswith(('.c', '.o', '.obj', '.py', '.h')):
            bin_names.add(fn)
print('test_* binaries under build/: %d' % len(bin_names))

# 3. Evidence: LastTest.log records across all trees.
recorded = set()
for dirpath, dirnames, filenames in os.walk(os.path.join(ROOT, 'build')):
    if dirpath.endswith(os.path.join('Testing', 'Temporary')):
        p = os.path.join(dirpath, 'LastTest.log')
        if os.path.exists(p):
            try:
                s = io.open(p, encoding='utf-8', errors='replace').read()
            except Exception:
                continue
            for m in re.finditer(r'\d+/\d+ Test:\s*([A-Za-z0-9_]+)', s):
                recorded.add(m.group(1))
print('tests with a LastTest record somewhere: %d' % len(recorded))

# 4. Source files for tests that are registered but never mentioned in any log.
missing = sorted(n for n in registered if n not in recorded)
print('registered but NEVER recorded: %d' % len(missing))
for n in missing[:40]:
    print('  ' + n)


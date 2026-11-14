import io, os, glob

ROOT = '/mnt/f/AEAD'
p = os.path.join(ROOT, 'docs', 'build', 'VERIFICATION_BUILD.md')
s = io.open(p, encoding='utf-8', errors='replace').read()

# Extract the log-index table rows and check each path.
rows = []
for ln in s.splitlines():
    if ln.startswith('| `build/') and ' | ' in ln:
        path = ln.split('|')[1].strip().strip('`')
        rows.append(path)

print('=== log index: %d entries ===' % len(rows))
missing = []
for rel in rows:
    full = os.path.join(ROOT, rel)
    ok = os.path.exists(full)
    if not ok:
        missing.append(rel)
    print('  %-52s %s' % (rel, 'present' if ok else '*** MISSING ***'))
print()
print('missing: %d' % len(missing))
for m in missing:
    print('  ' + m)


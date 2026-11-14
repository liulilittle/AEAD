import io, os, glob

ROOT = '/mnt/f/AEAD'
p = os.path.join(ROOT, 'docs', 'build', 'VERIFICATION_BUILD.md')
s = io.open(p, encoding='utf-8', errors='replace').read()

rows = []
for ln in s.splitlines():
    if ln.startswith('| `build/') and ' | ' in ln:
        path = ln.split('|')[1].strip().strip('`')
        rows.append(path)

print('=== log index: %d entries (glob-aware) ===' % len(rows))
missing = []
for rel in rows:
    full = os.path.join(ROOT, rel)
    ok = os.path.exists(full) or bool(glob.glob(full))
    if not ok:
        missing.append(rel)
    print('  %-52s %s' % (rel, 'present' if ok else '*** MISSING ***'))
print()
print('missing: %d' % len(missing))
for m in missing:
    print('  ' + m)

# For each missing one, is the producing script able to create it?
print()
print('=== producers ===')
probes = {
    'build/qemu-backend-verify/*.in_asm.log': 'scripts/qemu-verify-backend.sh',
    'build/scanner-capability/*': 'scripts/verify-scanner-capability.sh',
    'build/msvc-x64/build.log': 'scripts/build-msvc.ps1',
}
for pat, prod in probes.items():
    print('  %-46s <- %s (exists: %s)' % (pat, prod, os.path.exists(os.path.join(ROOT, prod))))


import io, os, re

ROOT = '/mnt/f/AEAD'
never = [
 'scripts/aead-mutation.sh',
 'scripts/build-perf-usability.sh',
 'scripts/check-cxx-overhead.sh',
 'scripts/cross-arch-identity.sh',
 'scripts/digest-mutation.sh',
 'scripts/ed25519/make_leaky.py',
 'scripts/ed25519/mk_cli_fixture.py',
 'scripts/floor-model/aes128gcm_arm.py',
 'scripts/floor-model/arm_costs.py',
 'scripts/gen-vectors.sh',
 'scripts/gen_des_sbox_variants.py',
 'scripts/gen_ed25519_base_table.py',
 'scripts/gen_ed25519_vectors.py',
 'scripts/oracle-diff.sh',
 'scripts/test-async-usability.sh',
]

# Build a corpus of every text file under scripts/, tests/, src/, CMakeLists.txt.
corpus = []
for base in ('scripts', 'tests', 'src', 'include'):
    for dirpath, dirnames, filenames in os.walk(os.path.join(ROOT, base)):
        dirnames[:] = [d for d in dirnames if d != '__pycache__']
        for fn in filenames:
            p = os.path.join(dirpath, fn)
            try:
                if os.path.getsize(p) > 4_000_000:
                    continue
                corpus.append((os.path.relpath(p, ROOT),
                               io.open(p, encoding='utf-8', errors='replace').read()))
            except Exception:
                pass
# plus top-level cmake/ctest files
for fn in ('CMakeLists.txt',):
    p = os.path.join(ROOT, fn)
    if os.path.exists(p):
        corpus.append((fn, io.open(p, encoding='utf-8', errors='replace').read()))

for rel in never:
    base = os.path.basename(rel)
    stem = base.rsplit('.', 1)[0]
    refs = []
    for crel, c in corpus:
        if crel.replace('\\', '/') == rel:
            continue
        if base in c or stem in c:
            line = c[:c.index(base if base in c else stem)].count('\n') + 1
            refs.append('%s:%d' % (crel, line))
    print('%-42s refs=%d %s' % (rel, len(refs), refs[:4]))


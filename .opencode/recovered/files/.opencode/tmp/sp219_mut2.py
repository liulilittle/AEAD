import io
import os
import shutil
import subprocess
import sys

SRC = ['src/x86/camellia_gfni512.c', 'src/x86/idea_avx2.c',
       'src/x86/aesni_seed.c', 'src/x86/rc2_body.inc']
BASE = '.opencode/backups/sp219'

for p in SRC:
    shutil.copy2(p, os.path.join(BASE, os.path.basename(p) + '.final'))
print('final baselines written:', len(SRC))

CLANG = 'build/wsl-release-native-clang'
GCC = 'build-deliver'


def obj(tree, src):
    return 'CMakeFiles/aead.dir/src/x86/%s.o' % src


def ninja(tree, target):
    p = subprocess.run(['ninja', '-C', tree, target],
                       capture_output=True, text=True)
    return p.returncode, p.stdout + p.stderr


def restore(path):
    shutil.copy2(os.path.join(BASE, os.path.basename(path) + '.final'), path)


def mutate_replace(path, old, new):
    s = io.open(path, encoding='utf-8', newline='').read()
    if old not in s:
        return False
    io.open(path, 'w', encoding='utf-8', newline='').write(s.replace(old, new, 1))
    return True


def mutate_eof(path):
    s = io.open(path, encoding='utf-8', newline='').read()
    if not s.endswith('\n'):
        return False
    io.open(path, 'w', encoding='utf-8', newline='').write(s[:-1])
    return True


CASES = [
    ('camellia-gcc-signconv', 'src/x86/camellia_gfni512.c', GCC,
     'camellia_gfni512.c', 'replace',
     '    __m512i slli = CAM_SLLI16(x, n);\n'
     '    __m512i srli = CAM_SRLI16(x, 8u - n);',
     '    __m512i slli = _mm512_slli_epi16(x, n);\n'
     '    __m512i srli = _mm512_srli_epi16(x, 8u - n);'),
    ('idea-no-newline', 'src/x86/idea_avx2.c', CLANG, 'idea_avx2.c', 'eof', None, None),
    ('seed-unused-attr', 'src/x86/aesni_seed.c', CLANG, 'aesni_seed.c', 'replace',
     'static inline __m128i SEED_MAYBE_UNUSED seed_s0(__m128i x)',
     'static inline __m128i seed_s0(__m128i x)'),
    ('rc2-variable-immediate', 'src/x86/rc2_body.inc', CLANG, 'rc2_avx512.c', 'replace',
     '    v = _mm512_inserti32x4(v, part[1][w], 1);',
     '    v = _mm512_inserti32x4(v, part[w], (unsigned)w);'),
]

bad = 0
for name, path, tree, sname, kind, old, new in CASES:
    ok = mutate_eof(path) if kind == 'eof' else mutate_replace(path, old, new)
    if not ok:
        print('SKIP     %-24s (anchor)' % name)
        bad += 1
        continue
    rc, out = ninja(tree, obj(tree, sname))
    log = '.opencode/tmp/sp219-mut-%s.log' % name
    io.open(log, 'w', encoding='utf-8').write(out)
    if rc == 0:
        print('SURVIVED %-24s <-- fix is not load bearing' % name)
        bad += 1
    else:
        lines = [l for l in out.splitlines() if 'error:' in l or 'FAILED' in l]
        print('RED      %-24s %d diagnostic line(s)' % (name, len(lines)))
    restore(path)

print('--- green after restore')
for path, tree, sname in [('src/x86/camellia_gfni512.c', GCC, 'camellia_gfni512.c'),
                          ('src/x86/idea_avx2.c', CLANG, 'idea_avx2.c'),
                          ('src/x86/aesni_seed.c', CLANG, 'aesni_seed.c'),
                          ('src/x86/rc2_body.inc', CLANG, 'rc2_avx512.c')]:
    rc, out = ninja(tree, obj(tree, sname))
    io.open('.opencode/tmp/sp219-mut-green.log', 'a', encoding='utf-8').write(out)
    if rc == 0:
        print('GREEN    %-24s %s' % (sname, tree))
    else:
        print('STILL RED %-23s %s' % (sname, tree))
        bad += 1

print('MUTATION RESULT: %s' % ('PASS' if bad == 0 else 'FAIL (%d)' % bad))
sys.exit(bad)


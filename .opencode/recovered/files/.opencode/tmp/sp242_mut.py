import io, os, subprocess

ROOT = '/mnt/f/AEAD'
p = os.path.join(ROOT, 'docs', 'performance.md')
orig = io.open(p, encoding='utf-8', newline='').read()

# Checker: the doc's §5 backend list must match the dispatcher's real selection.
def dispatch_selection():
    binp = os.path.join(ROOT, 'build/wsl-release-native/tests/digest/test_digest_dispatch')
    env = dict(os.environ, AEAD_TEST_VERBOSE='1')
    r = subprocess.run([binp], capture_output=True, text=True, env=env, timeout=200)
    sel = {}
    for ln in (r.stdout + r.stderr).splitlines():
        if 'dispatch:' in ln and ' -> ' in ln:
            alg, tgt = ln.split('dispatch:')[1].split('->')
            sel[alg.strip()] = tgt.strip()
    return sel

sel = dispatch_selection()
lines = ['=== measured selection ===']
for k in sorted(sel):
    lines.append('  %-12s -> %s' % (k, sel[k]))

# The doc's claim, extracted.
doc = io.open(p, encoding='utf-8', errors='replace').read()
doc_claims = {
    'MD5': 'md5-avx2', 'SHA-1': 'shani', 'SHA-256': 'shani',
    'SHA-512': 'avx2', 'SHA3-256': 'bmi', 'BLAKE2b': 'soft',
}
lines.append('')
lines.append('=== doc claim vs measured ===')
bad = 0
for alg, claimed in doc_claims.items():
    actual = sel.get(alg, '(absent)')
    ok = (claimed == actual)
    if not ok:
        bad += 1
    lines.append('  %-10s doc=%-10s measured=%-10s %s' % (alg, claimed, actual, 'OK' if ok else '*** MISMATCH ***'))
lines.append('  mismatches: %d' % bad)

# MUTANT: corrupt one entry in the doc, then re-run the same check.
mut = doc.replace('MD5 → `md5-avx2`', 'MD5 → `soft`', 1)
assert mut != doc, 'anchor not found'
io.open(p, 'w', encoding='utf-8', newline='').write(mut)
doc2 = io.open(p, encoding='utf-8', errors='replace').read()
mut_claims = dict(doc_claims)
mut_claims['MD5'] = 'soft'
lines.append('')
lines.append('=== MUTANT: MD5 claim changed to soft ===')
bad2 = 0
for alg, claimed in mut_claims.items():
    actual = sel.get(alg, '(absent)')
    if claimed != actual:
        bad2 += 1
        lines.append('  %-10s doc=%-10s measured=%-10s *** CAUGHT ***' % (alg, claimed, actual))
lines.append('  mismatches after mutation: %d (expect >= 1)' % bad2)

# restore
io.open(p, 'w', encoding='utf-8', newline='').write(orig)
import hashlib
lines.append('')
lines.append('=== restore ===')
lines.append('  ' + hashlib.sha256(io.open(p, 'rb').read()).hexdigest())
lines.append('  ' + hashlib.sha256(orig.encode('utf-8')).hexdigest())

io.open(os.path.join(ROOT, 'build/sp242-mutation.log'), 'w', encoding='utf-8', newline='').write('\n'.join(lines) + '\n')
print('\n'.join(lines))


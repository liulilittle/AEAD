import io, os

ROOT = '/mnt/f/AEAD'
p = os.path.join(ROOT, 'docs', 'performance.md')
s = io.open(p, encoding='utf-8', newline='').read()

old = """These rows were produced with the **portable** backend selected. They are
reproduced exactly today by forcing it (`AEAD_FORCE_BACKEND=soft` → Camellia
25.0 cpb, ARIA 84.0 cpb), which is why they are retained: they document the
cost of the no-SIMD path, not the cost of the library."""

new = """These rows were produced with the **portable** backend selected. Forcing it
today (`AEAD_FORCE_BACKEND=soft`) reproduces the same *ordering* — Camellia
19.9-21.2 cpb, ARIA 68.4-68.6 cpb, 3DES 138-143 cpb, SM3 11.4 cpb, i.e.
2.3x / 6.4x / 2.3x / 2.3x slower — but not the same absolute values, because the
old session also ran with a slower machine state (see the caveat above). They
are retained because they document the cost of the no-SIMD path, not the cost of
the library."""

if old in s:
    s = s.replace(old, new, 1)
    io.open(p, 'w', encoding='utf-8', newline='').write(s)
    print('soft-path numbers updated to today')
else:
    print('PATTERN NOT FOUND')


import io, os

ROOT = '/mnt/f/AEAD'
p = os.path.join(ROOT, 'docs', 'performance.md')
s = io.open(p, encoding='utf-8', newline='').read()

# 1) Mark the old table as superseded rather than deleting it (it is the
#    historical record that proves the fallback numbers).
old_tbl = """| Algorithm | Ours (TSC cpb) | OpenSSL | Ratio | Note |
| --- | --- | --- | --- | --- |
| 3DES-EDE3-ECB | 1096-1349 | 75-92 | **13.9-15.8x slower** | see 9.1 |
| Camellia-128-ECB | 43.2-49.0 | 11.0-12.8 | 3.8-3.9x slower | |
| ARIA-128-ECB | 67.2-78.2 | 12.7-17.1 | 4.4-5.3x slower | |
| SEED-ECB | 48.3-54.4 | 23.6-24.4 | 2.0-2.3x slower | |
| RC2-128-ECB | 64.8-82.5 | 39.7-42.5 | 1.6-2.0x slower | |
| SM3 | 16.8-19.4 | 6.8-10.1 | 1.9-2.6x slower | |
| IDEA-ECB | 27.8-34.1 | n/a | not comparable | OpenSSL has no IDEA |
| Ascon-Hash256 | 14.1-19.7 | n/a | not comparable | no OpenSSL implementation |"""

new_tbl = """#### Superseded 2026-10-22 table (kept as the fallback measurement)

These rows were produced with the **portable** backend selected. They are
reproduced exactly today by forcing it (`AEAD_FORCE_BACKEND=soft` → Camellia
25.0 cpb, ARIA 84.0 cpb), which is why they are retained: they document the
cost of the no-SIMD path, not the cost of the library.

| Algorithm | Ours (soft) | OpenSSL | Ratio | Note |
| --- | --- | --- | --- | --- |
| 3DES-EDE3-ECB | 1096-1349 | 75-92 | **13.9-15.8x slower** | portable path only |
| Camellia-128-ECB | 43.2-49.0 | 11.0-12.8 | 3.8-3.9x slower | portable path only |
| ARIA-128-ECB | 67.2-78.2 | 12.7-17.1 | 4.4-5.3x slower | portable path only |
| SEED-ECB | 48.3-54.4 | 23.6-24.4 | 2.0-2.3x slower | portable path only |
| RC2-128-ECB | 64.8-82.5 | 39.7-42.5 | 1.6-2.0x slower | portable path only |
| SM3 | 16.8-19.4 | 6.8-10.1 | 1.9-2.6x slower | portable path only |
| IDEA-ECB | 27.8-34.1 | n/a | not comparable | OpenSSL has no IDEA |
| Ascon-Hash256 | 14.1-19.7 | n/a | not comparable | no OpenSSL implementation |"""

if old_tbl in s:
    s = s.replace(old_tbl, new_tbl, 1)
    print('old table marked superseded')
else:
    print('TABLE PATTERN NOT FOUND')

# 2) Replace the "why these are slower" explanation.
old_expl = """### 9.1 Why these are slower, stated plainly

These are **portable C99 reference implementations**, and that is the whole
explanation:"""

new_expl = """### 9.1 Why the old table said "slower" (and what actually runs)

The 2026-10-22 numbers were **not** wrong as measurements -- they measured the
portable path. They were wrong as a claim about the library, because the
dispatcher had already been extended to select accelerated kernels for these
primitives and the harness never asked which one ran. Both benchmark harnesses
(`bench_phase10.c` and `bench_ratio.sh`) call the library's public
`*_encrypt_blocks` entry point and neither sets `AEAD_FORCE_BACKEND`, so the
result silently tracks whatever the library latches. That is the defect: a
benchmark that does not name the backend it measured cannot be compared across
revisions.

Today the dispatcher selects:

| Primitive | Kernel selected by `auto` | Portable fallback |
| --- | --- | --- |
| Camellia | `gfni` (16 blocks in the GFNI S-box) | `camellia_soft.c` |
| ARIA | `gfni` / `gfni512` | `aria_soft.c` |
| SEED | `gfni` | `seed_soft.c` |
| 3DES / DES-EDE3 | `des_bitsliced_avx2` (128 blocks in parallel) | `des_soft.c` |
| SM3 | portable core (no SHA extension covers SM3) | same |
| IDEA / Ascon-Hash256 | portable core (no accelerated kernel exists) | same |

Forcing `AEAD_FORCE_BACKEND=soft` reproduces the old table; forcing `gfni`
reproduces the new one. **Both are real**; the table must say which it used.

The earlier explanation for the gaps was:

These were **portable C99 reference implementations**, and that was the whole
explanation at the time:"""

if old_expl in s:
    s = s.replace(old_expl, new_expl, 1)
    print('explanation replaced')
else:
    print('EXPLANATION PATTERN NOT FOUND')
    i = s.find('### 9.1')
    print(repr(s[i:i+300]))

io.open(p, 'w', encoding='utf-8', newline='').write(s)


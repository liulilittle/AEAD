import io, os

ROOT = '/mnt/f/AEAD'
p = os.path.join(ROOT, 'docs', 'performance.md')
s = io.open(p, encoding='utf-8', newline='').read()

old = """**Backend (rule 1.9):** the 64-KiB column is the dispatcher's own choice on the
test host (x86-64 with SHA-NI/AVX2/AVX-512 available, so SHA-1/SHA-256/SHA-512
use their ISA kernels, SHA3/SHAKE use `sha3_avx512`/`sha3_bmi`, MD5 uses
`md5-avx2`, BLAKE2b/BLAKE2s use `blake2-avx2`); the 1-MiB column was measured
with the same selection. The `auto=0` tiers (`avx512`, `blake2-avx2`,
`md5-avx2` in some builds) are **not** what these rows describe — force them
explicitly with `AEAD_DIGEST_BACKEND=<tier>` if you need that path (see 7.2)."""

new = """**Backend (rule 1.9):** the 64-KiB column is the dispatcher's own choice on the
test host (x86-64, SHA-NI + AVX2 + AVX-512 + BMI available). The measured
selection is: MD5 → `md5-avx2`, SHA-1/SHA-224/SHA-256 → `shani`,
SHA-384/SHA-512/SHA-512/224/SHA-512/256 → `avx2`, SHA3-*/SHAKE* → `bmi`,
BLAKE2b/BLAKE2s → `soft`. The 1-MiB column was measured with the same selection.
The `auto=0` tiers are **not** what these rows describe — force them explicitly
with `AEAD_DIGEST_BACKEND=<tier>` if you need that path (see 7.2)."""

if old in s:
    s = s.replace(old, new, 1)
    io.open(p, 'w', encoding='utf-8', newline='').write(s)
    print('backend list corrected to the measured selection')
else:
    print('PATTERN NOT FOUND')
    i = s.find('**Backend (rule 1.9):**')
    print(repr(s[i:i+600]))


import io, os

ROOT = '/mnt/f/AEAD'
p = os.path.join(ROOT, 'docs', 'performance.md')
s = io.open(p, encoding='utf-8', newline='').read()

old = """### 9.2 What this means for the R12 goal

R12 asks for parity-or-better against OpenSSL. That goal was set for the
algorithms the library was originally scoped around (AES, SM4, ChaCha20), where
it is met. It is **not met** for the Phase 10 legacy/regional primitives, and
this document does not claim otherwise. The value of these implementations is
correctness, standard conformance and the absence of an external dependency for
suites that must exist but are rarely negotiated.

### 9.3 Reproduce

```sh
bash .opencode/tmp/bench_ratio.sh
```

The script builds `.opencode/tmp/p10-ratio/p`, runs three independent passes
pinned to core 2, and prints the byte-exactness verdict for each row."""

new = """### 9.2 What this means for the R12 goal

R12 asks for parity-or-better against OpenSSL. That goal was set for the
algorithms the library was originally scoped around (AES, SM4, ChaCha20), where
it is met. It was believed **not met** for the Phase 10 legacy/regional
primitives; that belief came from the superseded table above, which measured the
portable path. With the accelerated kernels the dispatcher actually selects,
3DES / Camellia / ARIA are 10-20x **faster** than OpenSSL and SM3 is at parity,
so the goal is met for every Phase 10 primitive that OpenSSL implements. The
remaining value of these implementations is correctness, standard conformance
and the absence of an external dependency for suites that must exist but are
rarely negotiated (IDEA, Ascon-Hash256, and SEED/RC2 where OpenSSL 3 has no
provider).

### 9.3 Reproduce

```sh
bash .opencode/tmp/bench_ratio.sh
```

The script builds `.opencode/tmp/p10-ratio/p` against
`build/wsl-release-native/libaead.a` (override with `AEAD_RATIO_LIB`), runs
three independent passes pinned to core 2, and prints the byte-exactness verdict
for each row. It times only the data pass on both sides.

To see which backend produced a row:

```sh
AEAD_FORCE_BACKEND=soft bash .opencode/tmp/bench_ratio.sh   # portable path
AEAD_FORCE_BACKEND=gfni  bash .opencode/tmp/bench_ratio.sh   # accelerated path
```"""

if old in s:
    s = s.replace(old, new, 1)
    io.open(p, 'w', encoding='utf-8', newline='').write(s)
    print('9.2 / 9.3 replaced')
else:
    print('PATTERN NOT FOUND')
    i = s.find('### 9.2')
    print(repr(s[i:i+400]))


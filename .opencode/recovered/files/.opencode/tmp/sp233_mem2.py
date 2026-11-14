import io

p = '.opencode/memory.md'
s = io.open(p, encoding='utf-8', newline='').read()

bullets = (
    "- **Restoring the dead TLS vector-freshness phase took four generators, not three, and the "
    "decisive step was proving reproducibility before writing any of them.** The two gates need "
    "`gen_tls10_vectors.py`, `gen_sp5_tls_vectors.py` (deterministic, byte-identical output) plus "
    "`gen_legacy_oracle.py` and `gen_oracle_vectors.py` (drive the OpenSSL oracle binaries). An "
    "independent Python probe first reproduced every committed value from fixed inputs: the "
    "TLS 1.0/1.1 PRF in `src/soft/kdf_soft.c:aead_tls10_prf()` splits the secret in half (MD5 gets "
    "the first ceil(n/2) bytes, SHA-1 the last), which a naive whole-secret probe gets wrong; the "
    "transcript is six fixed messages (4-byte header + body {0..7}); the RFC 5705 exporter uses "
    "label `tctp-data-v1`, seed cr||sr, and a 2-byte big-endian context length before the context. "
    "Mutating the PRF split or the exporter label each turned the corresponding gate red with "
    "`GATE FAIL: composition vectors are stale`, and restoring turned it green (SP233).\n"
    "- **A byte-diff gate is only meaningful if the generator derives its output rather than "
    "echoing the committed file.** For `tls_legacy_vectors.h` / `sp5_tls_vectors.h` every field is "
    "derivable from fixed inputs, so a fresh generator can be proven correct by reproducing them "
    "exactly; the oracle-generated headers, by contrast, contain real handshake randomness and must "
    "only be structure-checked (the gate writes the regeneration next to the committed file and "
    "never diffs it). When a gate demands byte equality from a generator, first confirm the "
    "committed data is actually deterministic — if it embeds captured randomness the gate can "
    "never pass (SP233).\n"
    "- **TLS 1.3 has no 48-byte master_secret: the oracle captures the exporter secret, whose "
    "length is the suite digest size.** `sp5_tls_oracle.h` stores `sp5_tls13_*_secret[32]` versus "
    "`sp5_tls12_*_secret[48]`, so a validator that hard-codes 48 rejects valid TLS 1.3 output. "
    "Length-check per version, not per field name (SP233).\n"
)

marker = "- **Every ctest invocation overwrites"
i = s.index(marker)
j = s.find("\n- **", i + 1)
if j == -1:
    s = s.rstrip("\n") + "\n" + bullets
else:
    s = s[:j] + "\n" + bullets + s[j + 1:]

io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('memory.md updated')


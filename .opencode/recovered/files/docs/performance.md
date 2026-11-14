


















































### 1.6 Setup outside the timed region

Context creation, key expansion, EVP object allocation and the AAD feed all happen
**outside** the timer on both sides. Inside the timed region only the data pass
runs. Charging context creation to the timed region inflates the OpenSSL ratio by
about 20% and is not a real speedup.

### 1.7 A cpb below the theoretical floor is a bug

If a measured value falls below the hardware floor, the counter or the harness is
wrong, not the code. This has already caught one defect (a counter bug produced
0.0993 cpb below the 0.1103 floor).

### 1.8 A single run is never trusted

The same VAES CTR prototype measured 0.085–0.156 TSC cpb across 7 runs (+/-40%).
Repeat before believing any ratio, and compare absolute cpb rather than ratios when
the machine load changes.















































































































































































































































































































































































































































































































































































































































































































































































- **The NTT is the dominant cost** in all three operations at every parameter set.

---

## 7. 如何复现 / How to reproduce

### 7.1 Build

```sh
cd /mnt/f/AEAD
bash scripts/build-wsl.sh release native
```

### 7.2 Digests (the A/B/B/A harness)

```sh
cmake --build build/wsl-release-native --target bench_digest
./build/wsl-release-native/tests/digest/bench_digest
```

Output: a table of `algorithm | ours | openssl | ratio` at 64 KiB, median of 9.
Requires `libcrypto`.

### 7.3 x86 backend kernels

```sh
cmake --build build/wsl-release-native --target bench_x86
./build/wsl-release-native/tests/x86/bench_x86
```

Output: per-backend `min | median | max | vs soft` at 8 KiB and 64 KiB, for
aes-ctr, sm4-ctr and ghash.

### 7.4 Post-quantum

```sh
cmake --build build/wsl-release-native --target bench_mlkem bench_mldsa
./build/wsl-release-native/tests/pq/bench_mlkem
./build/wsl-release-native/tests/pq/bench_mldsa
```

### 7.5 C++ facade overhead

```sh
bash scripts/check-cxx-overhead.sh
```

Or directly:































































































































./build/wsl-release-native/tests/pq/bench_mlkem
./build/wsl-release-native/tests/pq/bench_mldsa
bash scripts/check-cxx-overhead.sh                      # C++ 门面 2% 门禁
```

测量前先看 `cat /proc/loadavg`：32 线程机器上 1 分钟均值高于约 2 时应稍后重测。

## 9. Phase 10 primitives (TLS/SSL legacy and regional ciphers)

Measured 2026-10-22 on the same machine (Ryzen 9 7945HX, TSC 2.4952 GHz),
64 KiB, interleaved A/B/B/A, median of 9, every row byte-exact against
OpenSSL 3.0.13 before its ratio was recorded.

**Read the caveat before using these numbers.** The AES-128-CTR control in this
session measured 0.29-0.40 TSC cpb, while section 3 records 0.155 from an
earlier session on the same host. A fixed integer-workload control moved by the
same factor, so this is a machine-state difference (governor / thermal / load),
not a harness change. Absolute cpb from this session are therefore **not
















timed on each side (see the fairness note below). 8 KiB gives the same ratios.

**Fairness note, because the old table violated it.** The original harness
(`bench_phase10.c`) built a fresh OpenSSL context inside the timed region on
every repetition, while our side reused one pre-built key schedule. That
asymmetric overhead is what made OpenSSL look fast. A throughput comparison
must time the same operation on both sides.

**Read the caveat before using these numbers.** The AES-128-CTR control in the
2026-10-22 session measured 0.29-0.40 TSC cpb, while section 3 records 0.155
from an earlier session on the same host. A fixed integer-workload control
moved by the same factor, so this is a machine-state difference (governor /
thermal / load), not a harness change. Absolute cpb from that session are
therefore **not
comparable** to section 3. The **ratios** are comparable, because both sides are
measured in the same process and any global slowdown cancels.

| Algorithm | Ours (TSC cpb) | OpenSSL | Ratio | Note |
| --- | --- | --- | --- | --- |
| 3DES-EDE3-ECB | 1096-1349 | 75-92 | **13.9-15.8x slower** | see 9.1 |
| Camellia-128-ECB | 43.2-49.0 | 11.0-12.8 | 3.8-3.9x slower | |
| ARIA-128-ECB | 67.2-78.2 | 12.7-17.1 | 4.4-5.3x slower | |
| SEED-ECB | 48.3-54.4 | 23.6-24.4 | 2.0-2.3x slower | |
| RC2-128-ECB | 64.8-82.5 | 39.7-42.5 | 1.6-2.0x slower | |
| SM3 | 16.8-19.4 | 6.8-10.1 | 1.9-2.6x slower | |
| IDEA-ECB | 27.8-34.1 | n/a | not comparable | OpenSSL has no IDEA |
| Ascon-Hash256 | 14.1-19.7 | n/a | not comparable | no OpenSSL implementation |

### 9.1 Why these are slower, stated plainly

These are **portable C99 reference implementations**, and that is the whole
explanation:

- **3DES at 14-16x** is the largest gap and the least surprising. OpenSSL uses a
  bitsliced 3DES that encrypts many blocks in parallel; this implementation
  walks one block at a time through `aead_des_ede3_many`. A bitsliced version is
  the only way to close it, and it has not been written.
- **Camellia / ARIA / SEED / RC2** are single-block table-driven designs with no
  SIMD kernel. Their gaps (1.6-5.3x) are the normal cost of that choice.
- **SM3** is a portable Merkle-Damgard core. The x86 SHA extensions cover




























  walks one block at a time through `aead_des_ede3_many`. A bitsliced version is
  the only way to close it, and it has not been written.
- **Camellia / ARIA / SEED / RC2** are single-block table-driven designs with no
  SIMD kernel. Their gaps (1.6-5.3x) are the normal cost of that choice.
- **SM3** is a portable Merkle-Damgard core. The x86 SHA extensions cover
  SHA-1/SHA-256, not SM3, so there is no instruction-level shortcut available;
  OpenSSL's advantage is its AVX2/AVX-512 multi-buffer path.

**Correctness is not affected.** Every row was verified byte-exact against
OpenSSL (or, for IDEA and Ascon, against published KAT vectors) before being
timed; the benchmark prints `*** MISMATCH ***` and refuses to report a ratio if
the bytes differ.

### 9.2 What this means for the R12 goal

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
pinned to core 2, and prints the byte-exactness verdict for each row.

### 9.4 Measurement defects found and fixed while producing this table

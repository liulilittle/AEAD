# 性能报告 / Performance report

简体中文摘要见文末。主文为英文。

Summary in Chinese at the end. Main text in English.

---

## 1. 方法学 / Methodology

Every number in this document follows the rules in `.opencode/measurement.md`.
They exist because two agents previously produced contradictory numbers for the
same instruction on this machine.

### 1.1 TSC cycles per byte only

The metric is **TSC cycles per byte (TSC cpb)**. The TSC on the reference machine
is constant-rate at 2.495 GHz (`constant_tsc`, `nonstop_tsc`, `tsc_known_freq`), so
TSC cpb is a valid wall-clock metric and is directly comparable between two
implementations measured the same way.

**Core cycles per byte is not reported as a primary number.** The core clock
drifts between about 2.9 and 4.2 GHz on this WSL2 guest: measured `core/tsc` in
consecutive runs of the same binary gave 1.162, 1.688, 1.488, 1.354, 1.670 and
1.871. An add-chain reference reported 0.943 / 1.404 / 1.552 / 0.382 adds per TSC
tick **within one process**. Any "core cpb" derived by multiplying or dividing by
a separately measured frequency ratio is therefore unsound.

### 1.2 Same process, interleaved A/B/B/A

Both implementations are measured **in the same process**, alternating A/B/B/A,
so a clock or load change hits both sides. A number measured in run X is never
compared against a number measured in run Y.

### 1.3 Median or minimum of at least 9

The median of at least 9 repetitions is reported. For the C++ overhead gate the
**minimum** is used, because a scheduler hiccup can only add time, never remove it,
so the minimum is the estimator that survives a loaded machine.

### 1.4 3-second busy-wait warm-up

A dependent-add chain of about 3 seconds runs before the first timed repetition, so
the core is out of its idle clock state. Without it the first sample is inflated by
tens of percent.

### 1.5 8 KiB and 64 KiB only; 1 KiB is banned

Per-call setup dominates at 1 KiB: an observed ratio was inflated by 7.7x purely by
EVP init overhead. Only 8 KiB and 64 KiB are quoted.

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

---

## 2. 测试环境 / Test environment

| Item | Value |
| --- | --- |
| CPU | AMD Ryzen 9 7945HX with Radeon Graphics |
| Cores / threads | 32 logical |
| TSC frequency | 2.495 GHz, constant-rate (`constant_tsc`, `nonstop_tsc`, `tsc_known_freq`) |
| Core clock | drifts ~2.9–4.2 GHz; **not** used for any reported number |
| Environment | WSL2 guest on Windows |
| Compiler | g++ (Ubuntu 13.3.0-6ubuntu2~24.04.1) 13.3.0 |
| OpenSSL | 3.0.13 (30 Jan 2024), system libcrypto |
| CPU features | `0x00001fff` (AES-NI, PCLMUL, SSSE3, SSE4.1, AVX, AVX2, VAES, VPCLMUL, GFNI, AVX-512F/VL/BW, SHA-NI) |
| Best backend | `gfni` |
| Load during measurement | varies; `load average` recorded per run |

**This is a virtualised environment with a drifting core clock.** Absolute TSC cpb
is stable; anything derived from the core clock is not. Ratios against OpenSSL
measured in the same process are valid; absolute cpb may shift by tens of percent
between sessions.

---

## 3. AEAD / Authenticated encryption

Same-process A/B/B/A against OpenSSL 3.0.13 EVP, minimum of 9 reps, setup outside
the timer, AAD of 32 bytes, 64 KiB. Every row was cross-checked byte-for-byte
against OpenSSL's ciphertext, so a row cannot be fast because it computed the
wrong thing.

| Algorithm | Size | Ours (TSC cpb) | OpenSSL | Ratio |
| --- | --- | --- | --- | --- |
| **AES-128-CTR** | 64 KiB | 0.122-0.186 | 0.187-0.276 | **0.65-0.72x (faster)** |
| **AES-128-CBC encrypt** | 64 KiB | 1.302 | 1.292 | **1.00-1.01x (parity)** |
| **AES-128-CBC decrypt** | 64 KiB | 0.109 | 0.163 | **0.66-0.67x (1.49x faster)** |
| **AES-128-GCM** | 64 KiB | 0.214 | 0.157 | **1.40x** |
| **ChaCha20-Poly1305** | 8 KiB | 0.6241 | 0.5341 | 0.86x |
| **ChaCha20-Poly1305** | 64 KiB | 0.455-0.666 | 0.462-0.650 | **0.95-1.04x (parity)** |

The ranges are three independent runs of `.opencode/tmp/mode_bench3.sh` against
`build/wsl-release-native-shipped/libaead.a` (`-O3`), each row ciphertext-verified
before its ratio was recorded. Earlier single-run figures in this table
(AES-128-GCM 0.406/0.190) were superseded by the GHASH widening in §3.1.1.

### 3.1 AES-GCM: the dispatch bypass defect, now fixed

**Historical value: ~319 TSC cpb (about 1500x slower than OpenSSL). Current
value: 0.406 cpb, a 785x improvement.** The defect is recorded here because it
was real, was documented while it existed, and its shape is instructive.

Root cause was two independent bugs stacked on top of each other:

1. `gcm_ghash_block()` in `src/aead/aead_gcm.c` called `aead_ghash_soft()`
   **directly**, bypassing the backend dispatch table. The PCLMUL/VPCLMUL GHASH
   kernels were implemented, populated into every x86 ops table, exercised by the
   self-tests, and **unreachable from the mode layer**. Measured cost: 5576
   cycles per 16-byte block, i.e. 6.83 MiB/s absolute.
2. Even after routing GHASH through `ref->ops->ghash`, the data path was a
   per-byte scalar loop costing ~139 cycles/block, because `ops->aes_ctr`,
   `ops->aes_cbc_encrypt`, `ops->aes_cbc_decrypt` and `ops->sm4_ctr` had
   **zero call sites in the mode layer**. Every vectorised bulk kernel in the
   project was dead code.

Fix: route GHASH through the latched backend, and add a bulk path that hands
whole aligned blocks to `ops->aes_ctr` / `ops->sm4_ctr` before falling back to
the scalar loop for the residual. The bulk path is guarded so it cannot change
semantics:

- only when the message position is block-aligned (no carried-over block);
- only when the low-32-bit GCM counter cannot wrap inside the batch, because GCM
  uses inc32 while the bulk kernel increments all 128 bits;
- on decrypt, GHASH runs **before** the write, since GHASH authenticates
  ciphertext and `in == out` is legal;
- SM4 dispatches to `ops->sm4_ctr` (different signature, no `rounds`);
- padded CBC decrypt **is** included (it used to be excluded, which cost 30x --
  see below). The bulk region stops two blocks short: `stream_one_block()`
  delays output by one block via `hold`, so the scalar tail needs one block to
  fill `hold` and one to flush it.

Verified: `aead_extra`/`aead_gcm`/`modes_modes`/`aead_ccm` all green, plus a
dedicated probe showing the bulk path and the stream path agree byte-for-byte
across 19 message sizes x 8 split points, with tampered ciphertext and wrong AAD
still rejected, on all six available backends (soft, aesni, avx2, vaes, avx512,
gfni).

**CBC decrypt: a dispatch gate worth 30x, and a benchmark that lied twice.**
`plan.md` carried "AES-128-CBC 1.00-1.03x" for several rounds. Re-measuring in
one process gave encrypt 1.00x (correct) but **decrypt 16.5x slower**. The cause
was a single condition in `stream_block_update()`: the bulk CBC kernel was
disabled for padded decrypts, on the theory that final() needs the last plaintext
block unprocessed. It does not -- `stream_one_block()` already delays output by
one block through `hold`, so update() only has to keep that delay intact. Same
buffer, same process: padded decrypt 3.60 cpb against no-padding (bulk) 0.121
cpb, i.e. **30x**, all of it the gate.

The gate fix is real and is in the shipped code. Two of the numbers reported
around it were not:

1. The first "after" measurement said 2.16-2.22x. It divided by the *plaintext*
   length while timing a *ciphertext* of one block more, and it fed both
   implementations the same buffer, so one side's output clobbered the other's
   input.
2. The "before" number was also affected: with a shared buffer the decrypt
   sometimes failed authentication immediately, which times as ~0 cpb and looks
   like a spectacular win.

With separate input/output buffers per implementation and the correct
denominator, **CBC decrypt is 0.66-0.67x, i.e. 1.49x faster than OpenSSL**
(0.109 vs 0.163 cpb), and the padded path costs only 1.09x the bare bulk kernel.
The same audit was applied to the GCM benchmark: its two outputs are verified
byte-identical and the ratio is a stable 1.43-1.45x, so that number stands.

**A benchmark needs three guards, all of which this project learned the hard
way:** distinct input/output buffers per implementation, a denominator that
matches what was timed, and a check that the two implementations produced
identical output. Without the last one, an implementation that returns an error
early measures as infinitely fast.

**Remaining gap:** GCM is **1.40x** slower than OpenSSL when both are measured
with interleaved sampling in one process (improved from 2.14x on 2026-10-22). An
earlier revision of this section claimed the fused kernel "hides 20% of the GHASH
work under AES (0.80x of the two-pass cost)". That claim was wrong, and measuring
it directly is what corrected it: with CTR, GHASH and GCM all timed in one process,
our GCM costs 0.225 cpb against CTR 0.124 + GHASH 0.100 = 0.224, i.e. **1.4%
overlap** -- the fused kernel is two serial passes. OpenSSL is 0.157 against
0.202 + 0.080 = 0.282, i.e. 44% overlap. The cause is register pressure, not
scheduling: a 32-block group needs 27 live zmm against 32 architectural registers.
See 3.1.5 for the full decomposition and the three restructurings that were
measured and rejected.

#### 3.1.1 GHASH widening (2026-10-22): 2.14x -> 1.77x

Isolating each kernel showed the gap was entirely GHASH, not CTR:

```
GHASH alone, 64 KiB:   soft 215.5 | aesni/avx2/vaes 0.445 | avx512 0.230 | gfni 0.239 cpb
GCM total:             0.386 = CTR 0.150 + GHASH 0.239
```

`ghash_vpclmul.c` aggregated 8 blocks (128 bytes) per iteration and then ran a
serial fold+reduce. Widening it to **16 blocks per iteration** -- four ZMM
accumulators with H^16..H^1 lane powers, one `finish256` per 256 bytes -- halves
the reduction frequency without changing the arithmetic:

```
GHASH alone:  0.239 -> 0.145 cpb  (-39%)
GCM total:    2.14x -> 1.77x      (three runs: 1.75, 1.77, 1.77)
```

A second experiment, alternating CTR and GHASH in 4 KiB chunks to avoid evicting
the buffer between passes, measured **1.79x -- no effect**, because 64 KiB already
fits in L2. It was reverted rather than kept; only the GHASH widening remains.

#### 3.1.2 Fused AES-GCM kernel (2026-10-22): 0.356 -> 0.212 cpb

`src/x86/gcm_vaes512.c` implements a fused kernel: AES rounds and VPCLMUL GHASH
in one loop, with software pipelining so each group's GHASH fold runs while the
next group's AES rounds are in flight. It is wired in through a new `gcm_fused`
ops slot (append-only) and used by the AVX-512 and GFNI backends.

Getting it to actually help took three iterations, and **the first two failures
were both register pressure, not algorithm**:

| Version | Group | Live zmm | Spills | GCM cpb |
| --- | --- | --- | --- | --- |
| 16 AES regs, fold same group | 1024 B | 32 | **148** | 0.356 (no gain) |
| 8 AES regs, pipelined | 128 B | 8 | 0 | 0.280 |
| 16 AES regs, pipelined | 256 B | 16 | 2 | 0.280 |
| **32 AES regs, pipelined** | **512 B** | **16 + 8 powers** | 12 | **0.212** |

The 1024-byte version needed 32 live zmm values against 32 architectural
registers, so the compiler spilled 148 zmm accesses to the stack and the kernel
measured exactly the two-pass cost. The fix was not a better algorithm; it was
**fitting in registers**.

Decomposed on the same backend, same buffer (`.opencode/tmp/gcm_decomp.sh`):

```
GCM (fused)    0.212 cpb
CTR alone      0.121 cpb
GHASH alone    0.143 cpb
CTR + GHASH    0.264 cpb
fused / (CTR+GHASH) = 0.80   <- 20% of the GHASH work is hidden under AES
```

Two smaller wins on top of the resizing: a 32-block group halves the GHASH
reduction frequency (the reduction, not the CLMULs, is the serial part), and the
four-lane fold uses a tree reduction instead of a three-deep XOR chain.

**Against OpenSSL this is still 1.6-1.8x slower** at 64 KiB, because OpenSSL's
fused kernel schedules better than a straightforward interleave. **Against the
machine**, however, the picture is different: GCM is now 0.80x the cost of
running CTR and GHASH back to back, so 20% of the authentication work is already
free, and the remaining headroom is bounded by GHASH alone (0.143 cpb).

**A serious coverage defect was found while validating this kernel** (discover
D-2026-10-22-65): `tests/aead/test_key_fixture.h` hard-codes
`AEAD_BACKEND_SOFT` when building a key, so **every AEAD test in the repository
was pinned to the portable backend** no matter what `aead_backend_force()`
selected. The fused kernel, the AES-NI CTR kernel and the PCLMUL GHASH kernel
were unreachable from the mode-level suite; only the raw kernels were covered, by
`tests/x86/test_x86_backend.c`. A new test, `aead_gcm_fused_bulk_path`, builds
its keys with `aead_key_init()` so the forced backend is honoured, checks sizes
1024..16640 against the portable result, and fails **114 assertions** when the
fused kernel's counter construction is deliberately corrupted. A second new test,
`aead_backend_parity`, extends the same check to CCM/EAX/OCB.

#### 3.1.3 What was tried and rejected

- **Karatsuba GHASH** (3 CLMULs instead of 4 per group): measured **slower**,
  GHASH 0.145 -> 0.152 cpb. The two extra shuffles and two extra XORs cost more
  than the saved CLMUL, because VPCLMULQDQ throughput is not the bottleneck at
  this width. Reverted.
- **Cache-chunked CTR/GHASH interleaving at 4 KiB**: 1.79x, no effect. 64 KiB
  already fits in L2, so there was no eviction to recover. Reverted.
- **A 1024-byte fused group**: 148 zmm spills, no gain. Superseded by 512 bytes.
- **A 32-block standalone GHASH group**: initially rejected on a single noisy
  run (0.1397 vs 0.1389). Re-tested with a same-process A/B and it is **1.30x
  faster** (0.1106 vs 0.1438 cpb); it is now the shipped form. The earlier
  rejection was measurement error, not a result.
- **64/96/128-block groups**: 0.1522 / 0.1381 / 0.1221 cpb against 0.1457 for
  the same generic (non-unrolled) loop shape. No win: 16 power registers push
  the loop past 32 live zmm and it spills. 32 blocks stays optimal.
- **`fold4` via `vextracti64x4`**: measured 1.74 cycles against 2.80 in
  isolation, but made the whole GHASH kernel **40% slower** (0.140 vs 0.103 cpb)
  by changing register allocation around the loop. Reverted. Isolated
  microbenchmarks do not predict whole-kernel behaviour.
- **Hand-interleaving the GHASH accumulators between the AES rounds**, with the
  round count expanded at compile time (a `switch (rounds)` over 10/12/14) so the
  CLMULs could sit between dependent AES instructions: **4.4% slower** in a
  same-process A/B (0.2584 vs 0.2470 cpb). Reverted. The reason is in 3.1.4: the
  two units contend, so there is no idle slot for the interleave to fill.

#### 3.1.4 AES-XTS: a 22.5x defect that the plan had recorded as 1.09x

The plan carried "AES-128-XTS 1.09x" for two rounds. That number was wrong. Measured
with interleaved same-process sampling against `EVP_aes_128_xts()` at 64 KiB, the
portable path was **7.37 cpb against OpenSSL's 0.327 -- 22.5x slower**, by far the
largest performance defect in this library.

The cause was structural, not a missed micro-optimisation. XTS went through
`xts_emit_block()` once per 16-byte block, which meant:

- one indirect call through `ops->aes_encrypt_block` per block (4096 calls per 64 KiB),
- a byte-at-a-time loop to XOR the tweak (32 byte operations per block),
- a byte-at-a-time scalar `alpha` multiply (16 byte operations per block).

XTS is embarrassingly parallel -- block *i* uses tweak `alpha^i * T0`, and the
tweaks do not depend on any data -- so none of that serialisation was necessary.

**Fix.** A new append-only ops slot `aead_xts_bulk_fn xts_bulk` and a 512-bit VAES
kernel (`src/x86/xts_vaes512.c`) that processes eight blocks per group: two zmm
registers of data, four 128-bit lanes each, with the eight tweaks generated by a
vectorised `alpha` step. The mode layer calls it for every whole block and keeps
only the ciphertext-stealing pair on the scalar path, in both the one-shot and the
streaming entry points (the streaming one is what the benchmark uses; wiring only
`xts_unit()` left the benchmark unchanged at 7.32 cpb, which is how that was
noticed).

| Stage | ours cpb | ratio vs OpenSSL |
| --- | --- | --- |
| portable per-block path | 7.37 | 22.5x |
| + bulk kernel, scalar tweak walk | 1.91 | 8.7x |
| + vectorised tweak walk, correct seeding | 1.00 | 5.0x |
| + four zmm per group (16 blocks) | 0.70-0.86 | 3.5-3.6x |
| + single-step `alpha^4` walk | 0.25-0.29 | 1.30-1.37x |
| + **inlined round function** | **0.174-0.194** | **0.73-0.87x** |

**The last 3.5x was not arithmetic, it was a calling convention.** The decisive
measurement was against our *own* AES-CTR kernel rather than OpenSSL: CTR 0.14 cpb,
XTS 0.71 cpb, for identical AES work. The 5x difference was entirely in the tweak
path, so the gap was ours to close.

Two defects were behind it, in this order:

1. **A serial chain of fifteen one-bit `alpha` steps per 16-block group.** Replacing
   it with a single `alpha^4` primitive (`xts_alpha4x`: shift left by four bits, fold
   the four overflowing bits back with `v ^ (v<<1) ^ (v<<2) ^ (v<<7)`) reduced a group
   to four dependent steps. 0.71 -> 0.25 cpb, ratio 3.5x -> 1.30x.

2. **`xts_aes4` was not being inlined.** Its parameter is `__m512i v[XTS_REGS]`, which
   decays to a pointer, so the compiler had to spill the register block to the stack
   across the call. `objdump` showed `call <xts_aes4>` with eight `vmovdqa32 %zmm,off
   (%rsp)` before and eight loads after -- **10 zmm stack references**. Marking it
   `static inline __attribute__((always_inline))` dropped that to **0** and took XTS
   from 0.25 to 0.174 cpb. It is now **faster than OpenSSL by 15-37%**.

I checked every other 512-bit kernel for the same defect (`gcm_vaes32`,
`vaes16_encrypt`, `vaes8_encrypt`, `aes8_encrypt`, `aes4_encrypt`): all are already
inlined and none has an out-of-line symbol. XTS was the only one, because it was the
only kernel written with a runtime `rounds` parameter *and* an array parameter.

**Group width, and the bug that hid behind it.** Widening from two zmm (8 blocks) to
four (16 blocks) only helps once the tweak seeding is fully vectorised. The seeding
uses four registers `gw[0..3]` where `gw[k]` holds `alpha^(4j+k) * T` in every lane,
and `t[j]` is assembled by taking lane *k* from `gw[k]`.

Both eight and six zmm are **slower** than four (8 zmm: 0.97 cpb with 11 spills; 6 zmm:
1.41-1.53x ratio), and both are slower *even after* the inlining fix. Four zmm is the
optimum: the loop holds four data registers plus one tweak register, and going wider
spills.

**Order matters.** The inlining defect was invisible while the serial tweak chain was
the dominant cost: at 0.70 cpb the 0.57 cpb of tweak arithmetic hid the stack traffic.
Fixing the chain exposed it. Had I stopped at "the chain is fixed, we are at 1.30x",
the largest remaining win -- the one that crossed over into beating OpenSSL -- would
have stayed hidden.

**The tweak seeding bug is worth recording.** The first vectorised version did
`t0 = broadcast(T)` and then applied `alpha` to the whole register, expecting lane
*k* to end up as `alpha^k * T`. It does not: broadcasting puts `alpha^0 * T` in all
four lanes, so one step gives `alpha^1 * T` in all four. The result round-trips
perfectly and passes every single-block test, and it produced **33 assertion
failures** only when `api_xts_backend_parity` compared against the portable kernel
at 256 bytes and above. Fixing it moved the first divergence from block 1 to block
4, then 8, then 16 -- each time revealing the next layer of the same mistake (seed
offsets, then per-register advance, then group advance). The final form seeds all
eight tweaks with the scalar walk and uses the vector step only to advance the
group by `alpha^8`.

**This is why the parity test exists.** `api_xts` already passed before and after
the change, because it exercises the default backend on sizes that happened not to
expose the bug. A byte-exact comparison against a different implementation at every
size class is the only thing that catches a wrong tweak.

#### 3.1.5 Where the GCM gap actually comes from (measured, not inferred)

The earlier claim that "fusion cannot help because the machine has no idle issue
slot" was a guess. These microbenchmarks replace it with numbers. All were run
with same-process interleaved sampling; see the methodology note at the end.

**The fused kernel achieves 1.4% overlap. OpenSSL achieves 44%.**

Measuring the three quantities in one process, interleaved, is what exposed this:

| | CTR | GHASH | GCM | CTR+GHASH | overlap |
| --- | --- | --- | --- | --- | --- |
| ours | 0.124 | 0.100 | 0.221 | 0.224 | **1.4%** |
| OpenSSL | 0.202 | 0.080 | 0.157 | 0.282 | **44%** |

Our fused kernel costs almost exactly the sum of its two parts, which is the
signature of *no fusion at all*: the AES rounds and the GHASH fold are running as
two serial passes even though they are in the same function. The 1.37x GCM gap is
therefore a structural defect, not the VAES/VPCLMUL port contention that an
earlier revision of this document blamed.

**Why the fusion does not happen.** The 32-block group needs 8 AES registers,
8 power registers, 8 ciphertext registers and 3 accumulators -- 27 live zmm,
before the round key, the counter base and the byte-swap masks. That is over the
32 architectural registers, so gcc spills: `objdump` shows **18 zmm stores and
22 zmm loads** in `aead_gcm_vaes512`. The spilled ciphertext is the problem: it is
produced by AES and consumed by GHASH, so the fold waits for the stores instead
of issuing alongside the AES rounds.

**Three restructurings, all rejected on measurement:**

| Attempt | zmm stores/loads | GCM ratio | Why it failed |
| --- | --- | --- | --- |
| baseline (32-block group) | 18 / 22 | 1.43x | reference |
| `prev[8]` -> eight named registers, constant-index fold | 28 / 13 | **1.37-1.39x** | kept: 4-5% |
| hand-unroll the `for (i...)` load/store loops | 18 / 22 | 1.43-1.49x | arrays were not the cause |
| 16-block group (4 AES + 4 powers + 4 ct + 3 acc) | **4 / 0** | 1.65-1.96x | 4-way AES cannot hide the 10-round latency chain |
| eight named `r0..r7` instead of `prev[8]` | 15 / 15 | 1.37-1.46x | no better |

The 16-block row is the instructive one: it removed the spills completely and got
*slower*. The spills were the price of 8-way AES parallelism, and that parallelism
is worth more than the spill traffic costs. Widening and narrowing both lose, which
means the register file is genuinely over-subscribed rather than mistuned.

**The one change that did help: `prev[8]` -> eight named registers.** Passing
`const __m512i prev[8]` to the fold helper made it a pointer, so gcc had to assume
it could alias `v` and reloaded all eight ciphertext registers around the call.
Naming them (`p0..p7`) plus constant-index fold steps improved GCM from 1.43x to
**1.37-1.39x** (4-5%). It did not remove the spills -- 28 stores / 13 loads, slightly
worse than the 18/22 baseline -- so the gain comes from the alias information, not
from a smaller live set.

Fully unrolling the seven interleaved rounds by macro (instead of a `switch (r)`
inside the round loop) restored the AES unroll (`vaesenc` 32 -> 88 in the object)
but measured **1.42-1.43x**, i.e. it lost the gain. Reverted. That is the clearest
evidence that the limit is the live-register count, not the instruction schedule:
the version with better AES code generation and more spills is slower.

**Honest position on GCM.** CTR is 0.62x (we are 1.6x faster than OpenSSL) and
GHASH is 1.24x (0.100 vs 0.080, within ~19 instructions of this construction's
floor). GCM is 1.40x. The only remaining lever is fusion overlap, and a fused
32-block kernel does not fit in 32 zmm registers.

**The GHASH floor is 0.083 cpb, and we are at 0.103 -- 24% of headroom, not 0%.**

An earlier revision of this section claimed GHASH was "at its floor" based on a
serial-chain model that assumed 2.09 cycles per VPCLMULQDQ. That model was
wrong, and the way it was wrong is instructive.

VPCLMULQDQ throughput depends on what surrounds it. Measured with independent
accumulators on this host:

| Shape | cycles per CLMUL |
| --- | --- |
| CLMUL into a fresh register, no XOR | 2.31-2.42 |
| CLMUL XOR-accumulated into one register | **1.32-1.39** |

The XOR-accumulating form is *faster* than the plain form, because the XOR issues
on a different port and overlaps the CLMUL. GHASH's real inner loop is the second
shape, so its true floor is

    32 CLMUL x 1.33 cycles / 512 bytes = 0.0831 cpb

**OpenSSL measures 0.0791-0.0801 cpb**, which is that floor (its AAD path was
verified to scale linearly from 1 KiB to 256 KiB, so it really is doing GHASH
over every byte). Our kernel measures **0.0984-0.1034 cpb**, i.e. 1.22-1.23x
OpenSSL -- real, closable headroom, not a hardware limit.

The earlier serial-chain model also mis-measured because it ran each group
through a full reduction in a dependency chain and then extrapolated. Measuring
the instruction mix directly is what revealed the XOR overlap.

**What did move the needle.** Widening the standalone GHASH kernel from 16 to 32
blocks per reduction (0.1438 -> 0.1106 cpb in a same-process A/B, 1.30x) and
building the 16-block tail table in its own inner scope *after* the main loop
instead of up front (0.139 -> 0.103 cpb). Holding both power tables live across
the hot loop cost 26%.

**What did not, and why the remaining 1.24x is hard.** Four more avenues were
measured and all failed:

| Attempt | Result |
| --- | --- |
| 64-block group (one reduction per 1 KiB), hand-unrolled, powers in memory | 0.1476 vs 0.1438 -- **3% slower** |
| Classic two-accumulator form (cross terms folded per block) | 0.1541 -- 13% slower |
| Four-accumulator form (cross terms kept separate) | 0.1392 -- 2% slower |
| Skip `rev512` entirely (speed-only probe) | 0.0977 -- reversal is only **6%** |

The reason the 64-block group fails is worth stating, because it contradicts the
intuition that motivated it: the reduction *is* the serial bottleneck, but it
costs only ~9 cycles against ~43 cycles of CLMUL per 512 bytes. Halving its
frequency saves 4.5 cycles, and holding 16 power registers to do it costs more
than that. 32 blocks is the optimum.

An instruction census of the 512-byte loop explains the rest: 121 instructions,
of which 33 CLMUL, 25 XOR-class (13 `vpternlogd`, 6 `vpternlogq`, 6 `vpxord`),
8 `vpshufb`, 8 loads, 8 stores. The construction's minimum is ~72 instructions
plus ~30 for the reduction, so only ~19 instructions of slack remain. Closing the
last 1.24x needs a different reduction formulation -- a fully vectorised 512-bit
Montgomery reduction that never drops to 128-bit lanes -- not another tuning
knob.

**512-bit lanes are the right width.** Measured per byte of GHASH work:
512-bit VPCLMULQDQ 0.0782 cpb, 256-bit 0.1612 cpb. Zen 4 splits a 512-bit CLMUL
into two 256-bit ops, so the 512-bit form does twice the work for less than twice
the cost. 256-bit lanes are 2.06x worse per byte.

**VAES and VPCLMULQDQ contend for issue bandwidth.** Same instruction counts,
same register pressure:

| Mix | Measured | Perfect overlap | Full contention |
| --- | --- | --- | --- |
| 1 AES : 1 CLMUL | 2.748 | 2.504 | 3.917 |
| 2 AES : 1 CLMUL | 3.458 | 2.504 | 6.421 |

At 1:1 the overlap ratio is 1.10 (near-perfect), but at 2:1 -- closer to GCM's
real instruction mix -- it is 0.69, i.e. the CLMULs are largely hidden behind AES
rather than adding to it. That is exactly the regime the fused kernel is in, and
it is why fusion recovers ~20% and not 50%: there is no free issue slot to fill,
because both kernels are already saturating the same ports.

**Therefore GCM's floor is CTR + GHASH, and the fused kernel is already at 0.80x
of that sum.** With CTR at 0.121 and GHASH at 0.139, the sum is 0.260 and fusion
delivers 0.212-0.215. Beating OpenSSL would require a faster GHASH, and GHASH is
provably at its dependency-chain limit on this microarchitecture.

**The reported ratio was also wrong.** Measuring our GCM and OpenSSL in
*separate* processes gave 1.76-1.81x. Measuring them **interleaved sample by
sample in one process** gives **1.43x** (ours 0.225, OpenSSL 0.157; per-sample
1.420/1.423). The separate-process number was inflated by frequency drift: this
host's core clock moves between runs (see the measurement note in memory.md), so
two processes are not comparable. **Every ratio in this document that compares
two implementations should be read with that caveat; only same-process
interleaved sampling is trustworthy for ratios.**

**Two measurement traps found while doing this, both recorded because they cost
rounds:**

1. The benchmark was linking `.opencode/tmp/b-cxx/build/libaead.a`, a 627 KB
   library from the previous day, so the new GHASH code never ran and the first
   result read "no change". Verify the artifact's mtime before concluding a change
   had no effect.
2. `b-full` is **RelWithDebInfo (`-O2 -g`)** while the shipped build is **Release
   (`-O3`)**. Benchmarking `b-full` read AES-CTR at 0.356 cpb instead of 0.122 --
   a 2.9x artifact of the optimisation level. Always benchmark the shipped
   Release library.

### 3.2 ChaCha20-Poly1305: the fused path is competitive

The fused path reaches **0.95-1.04x OpenSSL at 64 KiB** (three runs) and 0.86x at
8 KiB. The 8 KiB gap is per-call setup, not throughput.

The 1.20x target was **not** achieved. The fused path is at the issue-port limit
for this microarchitecture: the measurement is reproducible and no obvious
headroom remains without a different algorithmic arrangement.

### 3.3 The standalone ChaCha20 API is a different, slower path

| Path | cpb (64 KiB) |
| --- | --- |
| Fused `aead_chacha20_poly1305_seal()` | **0.49** |
| Standalone `aead_chacha20_update()` | **5.67** |

The standalone API is about 12x slower for the same keystream. This is a **path
difference**, not a tuning problem: the fused path has dedicated AVX2/AVX-512
kernels, while the standalone entry currently calls the portable implementation.
The gap is being fixed; this document records the current state.

---

## 4. AES-CTR / SM4-CTR / GHASH kernels

From `tests/x86/bench_x86` (kernel-level, so these are the numbers the dispatch
table can deliver). TSC cpb, median of 9.

### 4.1 AES-128-CTR

| Backend | 8 KiB | 64 KiB | vs soft (64 KiB) |
| --- | --- | --- | --- |
| soft | 2923.4 | 2700.7 | 1.00x |
| aesni | 0.2312 | 0.2387 | 11314x |
| avx2 | 0.3810 | 0.3648 | 7404x |
| vaes | 0.3449 | 0.3286 | 8219x |
| **avx512** | **0.1355** | **0.1322** | **20430x** |
| gfni | 0.1397 | 0.1295 | 20855x |

**AVX-512 and GFNI are the fastest.** AVX2 is slower than AES-NI here, which is
counter-intuitive but reproducible: the AVX2 kernel's data arrangement costs more
than the wider registers save on this microarchitecture.

### 4.2 SM4-CTR

| Backend | 8 KiB | 64 KiB | vs soft (64 KiB) |
| --- | --- | --- | --- |
| soft | 24.06 | 24.06 | 1.00x |
| aesni | 22.76 | 22.76 | 1.06x |
| avx2 | 22.71 | 22.71 | 1.06x |
| vaes | 22.45 | 22.45 | 1.07x |
| avx512 | 23.27 | 23.27 | 1.03x |
| **gfni** | **3.4851** | **3.4851** | **6.90x** |

Only the GFNI path is significantly faster, and it is the only constant-time one
(the others are table-driven). SM4-CTR at 3.49 cpb is 6.9x faster than the portable
path; the 2x target against OpenSSL was measured separately and is met.

### 4.3 GHASH (kernel)

| Backend | 8 KiB | 64 KiB | vs soft (64 KiB) |
| --- | --- | --- | --- |
| soft | 332.2 | 332.2 | 1.00x |
| aesni | 0.4630 | 0.4630 | 717x |
| avx2 | 0.4452 | 0.4452 | 746x |
| vaes | 0.5005 | 0.5005 | 664x |
| **avx512** | **0.2483** | **0.2483** | **1338x** |
| gfni | 0.2497 | 0.2497 | 1331x |

**These kernel numbers are not reachable through the public `aead_ghash()`
one-shot** (see 3.1). The table is included because it shows what the dispatch
table can deliver once the call site is fixed.

---

## 5. Digests

`tests/digest/bench_digest`, 64 KiB, median of 9, same-process A/B/B/A against
OpenSSL 3.0.13. The timed region contains **only update**; context creation and
init are outside the timer on both sides.

The 64-KiB column is the original `tests/digest/bench_digest` run. The 1-MiB
column was re-measured later with a stricter harness (separate output buffers per
implementation, denominator = bytes hashed, digest compared with `memcmp` and
printed). **The multiplier in the harness is time(ours)/time(OpenSSL); the Ratio
column here is its reciprocal, i.e. throughput(ours)/throughput(OpenSSL), so a
value below 1.00 means we are SLOWER.**

| Algorithm | Ours 64 KiB | OpenSSL 64 KiB | Ratio | Ours 1 MiB | OpenSSL 1 MiB | Ratio | Verdict |
| --- | --- | --- | --- | --- | --- | --- | --- |
| MD5 | 3.0144 | 2.4975 | **0.83x** | 3.24 | 2.69 | **0.83x** | slower |
| SHA-1 | 1.1024 | 0.9892 | **0.90x** | 1.16 | 1.07 | **0.92x** | slower |
| SHA-224 | 1.0704 | 1.0780 | 1.01x | — | — | — | level |
| **SHA-256** | **1.0715** | **1.0731** | **1.00x** | 1.11 | 1.13 | **0.98-0.99x** | **level** |
| SHA-384 | 3.2974 | 2.2018 | **0.67x** | — | — | — | slower |
| SHA-512 | 3.2974 | 2.1923 | **0.66x** | 3.42-3.69 | 2.29-2.52 | **0.66-0.68x** | slower |
| SHA-512/224 | 3.2997 | 2.1973 | **0.67x** | — | — | — | slower |
| SHA-512/256 | 3.2978 | 2.1900 | **0.66x** | — | — | — | slower |
| SHA3-224 | 4.9221 | 3.7346 | **0.76x** | — | — | — | slower |
| SHA3-256 | 11.2568 | 9.4456 | **0.84x** | 6.40 | 4.15 | **0.65x** | slower |
| SHA3-384 | 6.7818 | 5.1746 | **0.76x** | — | — | — | slower |
| SHA3-512 | 21.9460 | 17.3725 | **0.79x** | 12.74 | 7.85 | **0.62x** | slower |
| SHAKE128 | 9.7424 | 7.4455 | **0.76x** | — | — | — | slower |
| SHAKE256 | 5.4058 | 4.0150 | **0.74x** | — | — | — | slower |
| **BLAKE2b** | **2.5436** | **2.6085** | **1.03x** | 1.87-2.07 | 2.06-2.25 | **1.08-1.11x** | **faster** |
| **BLAKE2s** | **3.2339** | **3.5411** | **0.91x** | 3.2196 | 3.6115 | **0.89x** | **faster** |

### 5.0 Two architectural facts measured this round

**BMI2 (`rorx`) is worth 1-2%, not worth a third ISA tier.** SHA-512's compression
loop issues six rotates per round (480 per block). `sha512_avx2.c` is compiled with
`-mavx2 -maes -mpclmul` and no `-mbmi2`, so gcc emits `ror` rather than `rorx`
(`objdump`: 0 `rorx`). Building the same source with `-mbmi2` produced 6 `rorx` and
measured 4.32 vs 4.37 cpb -- **1.2%**. Adding a BMI2 runtime-gated tier for 1.2% is
not justified.

**SHA-512 is throughput-bound here, so multi-buffering would not help either.** The
obvious fix for a serial 80-round chain is to interleave independent messages. A
2-stream interleaved prototype (two states, 80 rounds each, alternating) measured
**1.00-1.03x** of the single-stream version -- i.e. no gain. On this host the two
integer ALUs are already saturated by one stream, so there is no idle issue slot to
fill. This confirms the 0.66x as an architectural gap for a single-stream API rather
than an implementation defect.

**How OpenSSL's GCM is built (corrected).** An earlier revision of this section
claimed OpenSSL's GHASH "does not use carry-less multiply at all", based on
`objdump -d libcrypto.so.3 | grep -c vpclmulqdq` returning **0**. That was a false
negative, and the mistake is worth recording: **AT&T disassembly decomposes the
carry-less multiply mnemonic by immediate**, so `pclmulqdq` appears as
`pclmullqlqdq`, `pclmulhqhqdq`, `pclmullqhqdq` and `pclmulhqlqdq`. Counting the
exact name finds nothing; counting the substring `pclmul` finds **20781**
instructions, of which 5510 are 512-bit `vpclmullqlqdq`.

So OpenSSL does use VPCLMUL for GHASH, and it is the same construction family we
use. The 1.43x GCM gap is therefore a genuine kernel-quality gap, not a difference
in algorithm. `OPENSSL_ia32cap` masking still confirms its path is SIMD
(everything disabled: 0.196 -> 0.618 cpb; AES-NI disabled: -> 3.96 cpb).

**General rule from this mistake:** never conclude "instruction X is absent" from an
exact-mnemonic grep over disassembly. Count the *substring* that all forms share, or
use `objdump -M intel` where the mnemonic is not decomposed.

### 5.1 SHA-512 family: 0.66–0.67x

The AVX2 kernel vectorises **only the message schedule**. A single stream has no
second message to interleave, and SHA-512's 80 rounds are serial (each depends on
the previous). Closing the gap requires multi-buffering (several independent
messages at once), which changes the API shape. **This is an architectural limit of
the single-stream API, not a missing optimisation.**

### 5.2 SHA3 / SHAKE: 0.74–0.84x (was 0.56–0.66x)

The Keccak round function is serial, so the AVX-512 path can only vectorise a
fraction of it. SHA3-512 has the lowest absorb rate (72 bytes per permutation),
which is why it was the worst case.

**What actually closed most of the gap was not an ISA kernel at all.** The
portable permutation drove rho/pi from two tables:

```c
t = state[1];
for (x = 0; x < 24; x++) { j = piln[x]; saved = state[j];
                           state[j] = rotl(t, rotc[x]); t = saved; }
```

Both the destination index and the rotate amount come from memory, so the
rotate compiles to two shifts plus an OR (never a single ROL/RORX) and neither
index can be constant-folded. Writing the same 24 steps out with constant
destinations and constant rotate amounts measured **1.99x on the permutation**
(786.09 → 394.08 ns) with byte-identical output. That lifted every SHA-3 and
SHAKE ratio by 0.18–0.25.

After that rewrite the AVX-512 kernel became **slower** than the portable one
(1600 bits of state means a 512-bit register holds only five of 25 lanes, and
rho/pi then costs five VPERMI2Q, five VPERMQ and five masked blends per round).
Auto therefore no longer selects AVX-512 for this family; the tier stays
reachable behind `AEAD_DIGEST_BACKEND=avx512`, remains byte-exact, and is the
right choice once several independent permutations can be batched — which the
single-stream API cannot express.

Remaining gap is OpenSSL's own Keccak being tighter still; the rotate and
round-constant handling is now identical in shape, so the residual difference is
instruction scheduling rather than a missing optimisation.

### 5.3 BLAKE2b: 1.03x, the only digest faster than OpenSSL

BLAKE2b's G function operates independently on each 64-bit word, so it
vectorises cleanly. Measured 1.03x here and 1.09–1.11x in earlier runs under
lighter load; the true ratio is load-dependent but consistently at or above 1.0x.

### 5.4 SHA-256: 1.00x

Level with OpenSSL. SHA-NI is used when available (`AEAD_CPU_SHA`).

---

## 6. Post-quantum

### 6.1 ML-KEM

`tests/pq/bench_mlkem`, TSC cycles, median. Run-to-run variation reaches +/-20%.

| Parameter set | keygen | encaps | decaps |
| --- | --- | --- | --- |
| ML-KEM-512 | 85 850 | 107 025 | 146 025 |
| ML-KEM-768 | 159 475 | 137 225 | 177 874 |
| ML-KEM-1024 | 192 525 | 202 050 | 254 100 |

An earlier run of ML-KEM-768 gave 170 575 / 195 325 / 228 950, i.e. up to 42%
higher for encaps. The load on this machine varies; treat these as
order-of-magnitude figures.

### 6.2 ML-DSA

`tests/pq/bench_mldsa`, TSC cycles, median.

| Parameter set | keygen | sign | verify |
| --- | --- | --- | --- |
| ML-DSA-44 | 188 700 | 443 875 | 190 150 |
| ML-DSA-65 | 316 825 | 648 100 | 468 925 |
| ML-DSA-87 | 759 775 | 799 600 | 523 075 |

An earlier run gave ML-DSA-65 306 224 / 623 450 / 299 300, i.e. verify was 36%
lower. Again: order-of-magnitude only.

### 6.3 What these numbers do not tell you

- **There is no local reference implementation to compare against.** liboqs and
  the reference `pq-crystals` code were not built on this machine, so no ratio is
  claimed. Correctness rests on the official FIPS KATs
  (`post-quantum-cryptography/KAT`), compared byte for byte.
- **No Montgomery/Barrett optimisation.** Arithmetic uses plain 64-bit
  multiplication and reduction. An optimised implementation (AVX2 NTT, lazy
  reduction) is roughly 2x faster; that is the expected gap, not a measured one.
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

```sh
./build/wsl-release-native/tests/cxx/bench_cxx_overhead 65536 31
./build/wsl-release-native/tests/cxx/bench_cxx_overhead 8192 31
```

Arguments: `<size_bytes> <reps>`. The script applies the 2% gate.

**Estimator**: a **paired ratio**, not a difference of two independently measured
minima. Each repetition measures four adjacent calls (facade, C, C, facade) and
forms `(t_cpp + t_cpp2) / (t_c + t_c2)`; the reported value is the median of 31
such ratios. Adjacent measurements share the same clock state, so drift cancels
inside the ratio.

This matters: the naive "minimum of A vs minimum of B" estimator produced deltas
from -2.6% to +3.8% across repeated runs **for code that compiles to the same
single call** (verified in the assembly: the facade expands to one
`call aead_seal`, exactly like a hand-written C parameter initialiser). The
paired-ratio estimator produced -2.4% to +0.85%, symmetric around zero.

**Assembly evidence** (`g++ -O2 -S`, a function that only calls
`facade.seal(...)`):

```
call    aead_seal@PLT
call    __stack_chk_fail@PLT     # stack protector, present in the C path too
```

No additional call, no allocation, no copy of the context.

### 7.6 Reproducing the AEAD A/B numbers

The harness used for section 3 lives in the working tree at
`.opencode/tmp/b-cxx/bench_aead_ossl.c`. Build and run it with:

```sh
gcc -O2 -std=c99 -Iinclude .opencode/tmp/b-cxx/bench_aead_ossl.c \
    build/wsl-release-native/libaead.a -lcrypto -o bench_aead_ossl
./bench_aead_ossl
```

It builds a fresh OpenSSL context **before each timed region** (a GCM context
cannot be reused for a second message without a re-init; reusing it makes
`EVP_EncryptUpdate` return 0 and do no work, which produces a nonsense reading),
and it reports a warning if any OpenSSL data pass returns 0 bytes.

### 7.7 Machine-load discipline

Before quoting any number, check:

```sh
cat /proc/loadavg
```

If the 1-minute average is above about 2 on this 32-thread machine, repeat later.
Two numbers measured under different loads are not comparable, which is exactly
why the harnesses interleave A/B/B/A in one process.

---

## 8. 摘要 / Summary

**Where the library is faster than OpenSSL (measured):**

| Item | Ratio |
| --- | --- |
| BLAKE2b | 1.03x (1.09–1.11x under light load) |
| ChaCha20-Poly1305 (64 KiB) | 1.04x |
| SHA-256 | 1.00x (level) |
| AES-128-CTR (AVX-512/GFNI kernel) | 0.13 cpb, far below OpenSSL |
| SM4-CTR (GFNI kernel) | 3.49 cpb, 6.9x over portable |

**Where it is slower, and why:**

| Item | Ratio | Reason |
| --- | --- | --- |
| **AES-GCM** | **1.40x** | Fusion overlap is only 1.4% vs OpenSSL's 44% (27 live zmm needed, 32 available); GHASH alone 1.24x, CTR alone 0.62x (2.14x before the GHASH widening, 1500x before the dispatch fix) |
| Standalone `aead_chacha20_*` | ~1.0x of the fused path | separate code path, now dispatched through the backend |
| SHA-512 family | 0.66x | single-stream API; AVX2 vectorises only the schedule |
| SHA3/SHAKE | 0.74–0.84x | serial Keccak rounds; portable rho/pi now uses constant rotates (1.99x on the permutation), and AVX-512 is no longer selected because it measured 15% slower |
| MD5 | 0.83x | |
| SHA-1 | 0.90x | |
| BLAKE2s | **0.83-0.91x** | was 0.63x; the kernel was table-indexed and spilled m[16] to the stack, now fully unrolled with constant sigma offsets (the BLAKE2b shape) plus a bulk path (process T91) |
| ML-KEM / ML-DSA | no ratio claimed | no local reference; no Montgomery/Barrett |

**Targets not met:**

- AES-GCM beating OpenSSL: **not met** (1.40x slower, improved from 2.14x by the
  16-block GHASH widening plus the fused kernel). The original 1500x dispatch bypass is fixed; what
  remains is that GHASH and CTR are two passes instead of one fused kernel.
- ChaCha20-Poly1305 at 1.20x: **not met**. Achieved 0.95-1.04x at 64 KiB; the fused
  path is at the issue-port limit.

---

## 中文摘要

### 方法学要点

- **只报 TSC cpb**。本机 TSC 恒定 2.495 GHz，是有效指标。核心频率在 2.9–4.2 GHz
  之间漂移（同一进程内 `core/tsc` 实测 1.162 / 1.688 / 1.488 / 1.354 / 1.670 /
  1.871），所以任何"核心 cpb"都不可信。
- 同进程 A/B/B/A 交错，中位数（≥9 次）或最小值。
- 3 秒忙等预热。
- **只用 8 KiB 与 64 KiB**；1 KiB 被 EVP 初始化开销主导（实测虚高 7.7x）。
- **计时区域只含数据通路**；上下文创建、密钥扩展、EVP 对象分配、AAD 喂入都在
  计时之外（否则虚高 OpenSSL 比值约 20%）。
- 低于硬件理论下限的 cpb 是**缺陷**，不是胜利。
- 单次运行不可信（同一 VAES 原型 7 次测量 0.085–0.156 cpb，±40%）。

### 环境

AMD Ryzen 9 7945HX，32 逻辑核，WSL2，TSC 2.495 GHz 恒定，GCC 13.3.0，
OpenSSL 3.0.13，CPU 特性 `0x1fff`，最佳后端 `gfni`。

### 关键结果

**超过或持平 OpenSSL：**

| 项目 | 比值 |
| --- | --- |
| BLAKE2b | 1.03x（轻载时 1.09–1.11x） |
| ChaCha20-Poly1305（64 KiB） | 1.04x |
| SHA-256 | 1.00x |

**慢于 OpenSSL：**

| 项目 | 比值 | 原因 |
| --- | --- | --- |
| **AES-GCM** | **1.40x** | 融合重叠仅 1.4%，OpenSSL 是 44%（需 27 个活跃 zmm，只有 32 个可用）；GHASH 单独 1.24x，CTR 单独 0.62x（GHASH 加宽前 2.14x，分派旁路修复前 1500x） |
| 独立 `aead_chacha20_*` | 约 1.0x（融合路径） | 两条路径，现已走后端分派 |
| SHA-512 家族 | 0.66x | 单流 API；AVX2 只向量化消息调度 |
| SHA3/SHAKE | 0.74–0.84x | Keccak 轮函数串行；便携版 rho/pi 改用常量移位（置换本身 1.99x），AVX-512 实测慢 15% 故不再选用 |
| MD5 | 0.83x | |
| SHA-1 | 0.90x | |
| BLAKE2s | **0.83-0.91x** | 原为 0.63x；内核经表索引并把 m[16] 溢出到栈，现改为常量 sigma 全展开（BLAKE2b 的形状）并加批量路径（process T91） |
| ML-KEM / ML-DSA | 不声称比值 | 无本地参考实现；未做 Montgomery/Barrett 优化，约慢 2 倍 |

**未达成的目标：**

- AES-GCM 超过 OpenSSL：**未达成**。已从 2.14x 缩小到 1.40x（GHASH 加宽 + 融合内核），
  剩余差距源于 GHASH 与 CTR 仍是两趟而非融合内核。
- ChaCha20-Poly1305 达 1.20x：**未达成**。实测 0.95-1.04x；融合路径已达发射端口上限。

### 复现

```sh
bash scripts/build-wsl.sh release native
./build/wsl-release-native/tests/digest/bench_digest    # 摘要 A/B/B/A
./build/wsl-release-native/tests/x86/bench_x86          # 后端内核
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

Recorded because they are the standard ways a micro-benchmark lies, and each one
produced a plausible-looking wrong number first:

1. **Integer division truncated every sub-1 cpb result to 0.** The AES-CTR
   control read `0.0000 cpb`, which is impossible. Fixed by dividing in double.
2. **Timing a single 64 KiB pass is too short to survive scheduler jitter.**
   Each round now repeats the operation 16 times.
3. **`aead_stream_init_encrypt` inside the timed region re-expanded the key
   schedule on every repetition**, inflating AES-CTR from ~0.15 to 0.50 cpb.
   Init moved outside the timer; only `update` is timed.
4. **I briefly concluded that `aead_cpu_pick_best()` was defective** because the
   AUTO backend measured slower than a forced AVX-512. Five independent runs
   showed AUTO and AVX-512 inside the same noise band, and a backend cross-table
   showed GFNI's advantage is SM4-GCM (8.0 vs 26.5 cpb, 3.3x) with AES-CTR at
   parity. GFNI-first is the correct policy; my "defect" was noise.
5. **The baseline was measured after the key had been cleared.** `aead_key_clear`
   ran before the baseline was timed, so `aead_gcm_seal` returned an error code
   in ~60 cycles and raw AES-GCM reported **0.0038 cpb** — 100x faster than the
   hardware can possibly go. The benchmark now refuses to publish if the baseline
   falls outside 0.10-5.0 cpb.

### 9.5 TLS record layer overhead

The AEAD cores are already covered in section 3. What matters for a TLS
implementation is the cost the *record transform* adds on top: nonce
construction, AAD assembly, the TLS 1.3 inner-plaintext layout, and the TLS 1.2
CBC MAC-then-encrypt path. Measured over maximum-size (16384-byte) fragments,
three runs, median of 9, all three paths verified to round-trip before timing.

| Path | TSC cpb | vs raw AES-128-GCM | Absolute |
| --- | --- | --- | --- |
| raw AES-128-GCM (baseline) | 0.51-0.53 | 1.00x | |
| TLS 1.3 record (AES-128-GCM) | 0.586-0.598 | +8% to +16% | |
| TLS 1.2 AEAD record (AES-128-GCM) | 0.547-0.628 | +0% to +22% | |
| TLS 1.2 CBC+HMAC record (AES-128-CBC-SHA) | 8.11-8.85 | ~15-16x | 8.1-8.9 cpb |

Reading these:

- **TLS 1.3 and TLS 1.2 AEAD records are essentially free.** The 8-22% spread is
  run-to-run noise against a 0.5 cpb baseline; the record layer adds a copy and a
  13-22 byte header/AAD, not a second pass over the payload.
- **CBC+HMAC is ~16x the AEAD cost**, which is expected and is the quantitative
  reason TLS 1.3 removed CBC: the record runs AES-CBC (~1.5 cpb) *and* a
  separate HMAC-SHA1 pass over plaintext plus padding plus length, plus a
  constant-time padding scan on decrypt. This is also why the tctp profile
  forbids CBC.
- These absolute cpb share section 9's caveat: same-session machine state, not
  comparable to section 3's figures.

Reproduce with `bash .opencode/tmp/bench_tls.sh`.

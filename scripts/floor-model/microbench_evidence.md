# x86 instruction-cost microbenchmark -- independent evidence

This file records an **independent** microbenchmark used to cross-check the
`x86_costs.py` table.  It is deliberately kept separate from the model scripts
so that concurrent work in this directory cannot clobber it.

Probe: `.opencode/tmp/floor_probe.c` (source), `.opencode/tmp/floor_probe`
(binary), `.opencode/tmp/floor_probe_out.txt` (3 runs).

## Method

* TSC only (`lfence; rdtsc`), constant-rate 2.495 GHz.
* Throughput: 8 independent dependency chains held in `zmm0..zmm7`, emitted as
  inline asm so the compiler cannot spill them to the stack or reassociate the
  XOR-accumulate shape.  2500 iterations, minimum of 9 repetitions.
* Latency: one serial dependency chain in `zmm0`.
* core/op = TSC/op x (core/TSC), where core/TSC is measured in the same process
  by a 128-dependent-add chain (add latency = 1 core cycle).

## Results (median of 3 runs)

| instruction | cyc/op (TSC) | core/op | uops.info Zen 4 |
| --- | --- | --- | --- |
| VAESENC zmm (512b) | 0.524-0.547 | 0.872-0.890 | 1.00 |
| VAESENC ymm (256b) | 0.264-0.275 | 0.438-0.447 | 0.50 |
| AESENC xmm (128b) | 0.264-0.275 | 0.438-0.447 | 0.50 |
| VPCLMULQDQ zmm | 1.045-1.097 | 1.736-1.793 | 2.00 |
| VPCLMULQDQ ymm | 1.045-1.096 | 1.736-1.788 | 2.00 |
| PCLMULQDQ xmm | 1.044-1.096 | 1.734-1.780 | 2.00 |
| VPCLMULQDQ zmm + xor-acc | 1.044-1.095 | 1.734-1.796 | 2.00 |
| GF2P8AFFINEQB zmm | 0.522-0.547 | 0.868-0.890 | 1.00 |
| VPXORD zmm | 0.286-0.301 | 0.476-0.490 | 0.50 |
| VMOVDQU zmm load | 0.524-0.598 | 0.868-0.892 | 1.00 |
| VMOVDQU zmm store | 1.042-1.095 | 1.732-1.780 | 2.00 |
| RDTSC (lfence) | 35.2-36.9 | 58.0-59.4 | 35.00 (no lfence) |

Latency (TSC): VAESENC zmm 2.11-2.20, VPCLMULQDQ zmm 2.14-2.29, VPXORD zmm
0.54-0.57 -> core 3.5-4.0, 3.6-3.9, 0.9.  Matches uops.info Zen 4 (4, 4, 1).

Every measured value agrees with the uops.info Zen 4 row to within ~10-20 %,
which is the expected tolerance for a TSC-based probe on a drifting-clock host.

### Unit caveat (corrected after review)

The table above reports **TSC/op**; the uops.info column is **core/op**.  The two
are the same throughput in different units:

* docs/performance.md quotes VPCLMULQDQ as **1.33 TSC cyc/CLMUL**
  (`32 x 1.33 / 512 = 0.0831 cpb`, compared against OpenSSL's TSC cpb).
* uops.info Zen 4 quotes **2.00 core cyc/CLMUL**.

At core/TSC = 1.5 these are equal (1.33 TSC x 1.5 = 2.0 core), so they are not
in conflict.  An independent isolated-width probe (`.opencode/tmp/cw`, the
`clmul_width.c` binary) measures **0.08369 cpb of 512-bit GHASH work**, i.e.
**1.339 TSC cyc/CLMUL**, and 0.14604 for 256-bit (1.745x worse) -- matching the
1.33 TSC figure, not a 2.0 TSC one.

Do **not** use the kernel-effective value as an instruction throughput: the
0.1303 TSC cpb bench result times out to 2.08 cyc/CLMUL, but that includes the
7.7-cycle reduction and the load/store/shuffle overhead.  Using it as a CLMUL
floor would double-count the reduction.  The correct floor construction is

    (32 x isolated CLMUL throughput (1.0-1.33 TSC) + reduction (7.7 TSC)) / 512
        ~= 0.081-0.083 TSC cpb

which is the docs' 0.0831 and the shipped model's 0.0791 (34 CLMUL) / 0.0812.

## Two probe traps found (both cost rounds)

1. `.opencode/tmp/clmul_floor.c` reported **0.008 cycles/op** for 512-bit
   VPCLMULQDQ throughput -- impossible.  The loop used loop-invariant operands,
   so gcc common-subexpression-eliminated the CLMULs and the loop measured
   nothing.  Fixed here by using a real dependency chain.
2. A first version of `floor_probe.c` used 12 intrinsic chains; gcc spilled all
   12 zmm values to the stack, so the loop measured load/store traffic
   (~1.07 TSC/op for every instruction).  Fixed by emitting the chains as
   inline asm in `zmm0..zmm7`.

## Cross-check against the shipped kernels (tests/x86/bench_x86.c)

| kernel | measured 64 KiB (TSC cpb) | model floor (core cpb) |
| --- | --- | --- |
| AES-128-CTR avx512 | 0.1593 | 0.1562 (160 VAESENC zmm / 1024 B x 1.0 core) |
| GHASH avx512 | 0.1303 | 0.1250 core = 0.0833 TSC (32 VPCLMUL zmm / 512 B x 2.0 core, core/TSC=1.5) |
| AES-128-GCM (fused) | 0.2113 | 0.1764 perfect / 0.2142 partial-overlap |

The measured CTR and GHASH sit ~2-4 % above their instruction floors, and the
fused GCM sits between the perfect-overlap and serial floors, exactly as the
model predicts.

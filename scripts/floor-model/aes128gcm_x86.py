#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
aes128gcm_x86.py -- theoretical cycles/byte floor model for AES-128-GCM on
x86-64 (VAES + VPCLMULQDQ, AMD Zen 4).

What is modelled
----------------
The fused kernel in ``src/x86/gcm_vaes512.c`` and its shared GHASH building
blocks in ``src/x86/aead_ghash_vp_internal.h`` are decomposed into their two
independent execution streams:

  1. AES-CTR  -- AES-128 encrypts the counter blocks.
       per vector register (AES width ``w`` bytes = ``w/16`` blocks):
         1 x VPXORD  (round key 0)  +  9 x VAESENC  +  1 x VAESENCLAST
       plus the counter construction (1 broadcast + 1 VPADDD + 1 VPSHUFB),
       the plaintext XOR, and the 512-bit load/store pair.

  2. GHASH -- one reflected Montgomery multiply per 16-byte block, folded
     ``group_bytes/16`` blocks at a time with one reduction per group.
       per group:  (group_bytes/16) x VPCLMULQDQ_ZMM
                 + 1 x PCLMULQDQ  (the mont_reduce, 128-bit)
                 + 1 reduction
                 + (group_bytes/64) x VPSHUFB  (byte reverse)
                 + (group_bytes/64) x VMOVDQU64 (load)

AES and CLMUL are separate execution resources (FP0/1 vs FP0/1/2/3), so the
fused floor is ``max(CTR, GHASH)`` for a perfectly overlapped schedule and
``CTR + GHASH`` for a serial one.  Both are reported.

Block widths
------------
``aes_width`` is the AES interleave: 16 / 32 / 64 bytes = 1 / 2 / 4 blocks per
VAES instruction.  ``ghash_group`` is the number of bytes per GHASH reduction.
The task's matrix uses ``ghash_group = aes_width``; the shipped kernel uses
``aes_width = 64, ghash_group = 512`` and that configuration is reported as a
reference row.

Setup
-----
A fixed per-call cost (the H-power table and the AES key schedule) is charged
once and amortised over the message, which is what makes 8 KiB differ from
64 KiB.

Units
-----
Cycles are **core cycles**.  ``x86_costs.TSC_PER_CORE`` (0.5494, measured on
the reference host) converts to TSC ticks, matching the repository's cpb
convention.

Copyright waived (CC0-1.0).
"""

from __future__ import annotations

import argparse
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import x86_costs  # noqa: E402


# ---------------------------------------------------------------------------
# Static decomposition of the shipped fused kernel
# ---------------------------------------------------------------------------
AES_ROUNDS = 10          # 9 x VAESENC + 1 x VAESENCLAST

# AES blocks per vector instruction at each width.
AES_LANES = {16: 1, 32: 2, 64: 4}

# Which cost-table entry each AES width uses.
_AES_KEY = {16: "AESENC", 32: "VAESENC_YMM", 64: "VAESENC_ZMM"}

# GHASH: fold32 does 8 x accum4 (4 CLMUL each) = 32 VPCLMULQDQ_ZMM, and
# aead_gv_finish256's mont_reduce adds one 128-bit PCLMULQDQ.
GHASH_CLMUL_PER_BLOCK = 4        # p00, p11, p01, p10 (512-bit covers 4 blocks)
GHASH_MONT_REDUCE_CLMUL = 1      # 128-bit PCLMULQDQ in aead_gv_mont_reduce

# Calibrated cost of one GHASH reduction (aead_gv_finish256 + mont_reduce),
# in core cycles.  Task calibration: "7.7 归约 /512B".  The op-count estimate
# (8 x extract, 2 x bslli/bsrli, 6 x xor, 6 x shift, 3 x xor, 1 x clmul)
# is higher (~15-20); the calibrated value assumes the independent shifts and
# XORs overlap on FP1/2/3.  Recorded here rather than hidden.
REDUCTION_CYCLES = 7.7

# AES-128 key schedule (10 x AESKEYGENASSIST + rotates/xors), core cycles.
# Small and amortised; the exact count is not the bottleneck.
KEY_SCHEDULE_CYCLES = 40.0

# Bytes per 512-bit vector register.
ZMM_BYTES = 64


def aes_thr(width_bytes):
    """Reciprocal throughput of the AES round instruction at a width."""
    return x86_costs.thr(_AES_KEY[width_bytes])


def ctr_group_cycles(width_bytes, group_bytes):
    """Core cycles for the AES-CTR stream over one ``group_bytes`` group."""
    lanes = AES_LANES[width_bytes]
    n_blocks = group_bytes // 16
    regs = n_blocks // lanes

    aes = AES_ROUNDS * regs * aes_thr(width_bytes)
    # counter construction: 1 broadcast + 1 VPADDD + 1 VPSHUFB per register
    counter = (3 * regs + 1) * x86_costs.thr("VPSHUFB")
    xor_pt = regs * x86_costs.thr("VPXORD")
    loads = group_bytes // ZMM_BYTES
    load = loads * x86_costs.thr("VMOVDQU_LOAD")
    store = loads * x86_costs.thr("VMOVDQU_STORE")
    return aes + counter + xor_pt + load + store


def ghash_compute_cycles(group_bytes):
    """Core cycles for the GHASH *compute* stream (CLMUL + reduction).

    This is the task's GHASH floor formula: ``n_clmul x thr + reduction``.
    Loads and the byte-reverse are charged separately (``ghash_memory_cycles``)
    because in the fused kernel the 512-bit load is shared with the CTR stream.
    """
    clmul512 = group_bytes // 16
    clmul128 = GHASH_MONT_REDUCE_CLMUL
    clmul = (clmul512 + clmul128) * x86_costs.thr("VPCLMULQDQ")
    return clmul + REDUCTION_CYCLES


def ghash_memory_cycles(group_bytes):
    """Core cycles for the GHASH memory/shuffle overhead."""
    loads = group_bytes // ZMM_BYTES
    rev = loads * x86_costs.thr("VPSHUFB")
    load = loads * x86_costs.thr("VMOVDQU_LOAD")
    return rev + load


def ghash_group_cycles(group_bytes):
    """Core cycles for a standalone GHASH pass over one group."""
    return ghash_compute_cycles(group_bytes) + ghash_memory_cycles(group_bytes)


def setup_cycles(group_bytes):
    """Fixed per-call cost: H-power table + AES-128 key schedule."""
    powers = group_bytes // 16
    return (powers * (GHASH_CLMUL_PER_BLOCK * x86_costs.thr("VPCLMULQDQ")
                      + REDUCTION_CYCLES)
            + KEY_SCHEDULE_CYCLES)


def model(width_bytes, ghash_group, size_bytes, charge_setup=True):
    """Return the per-stream and fused core-cycle / cpb breakdown."""
    if size_bytes % ghash_group != 0:
        raise ValueError("size_bytes must be a multiple of ghash_group")
    groups = size_bytes // ghash_group

    ctr = ctr_group_cycles(width_bytes, ghash_group) * groups
    ghash = ghash_group_cycles(ghash_group) * groups
    ghash_compute = ghash_compute_cycles(ghash_group) * groups
    setup = setup_cycles(ghash_group) if charge_setup else 0.0

    fused_max = setup + max(ctr, ghash)
    fused_sum = setup + ctr + ghash
    return {
        "width": width_bytes,
        "ghash_group": ghash_group,
        "size": size_bytes,
        "groups": groups,
        "ctr_cycles": ctr,
        "ghash_cycles": ghash,
        "ghash_compute_cycles": ghash_compute,
        "setup_cycles": setup,
        "ctr_cpb": ctr / size_bytes,
        "ghash_cpb": ghash / size_bytes,
        "ghash_compute_cpb": ghash_compute / size_bytes,
        "setup_cpb": setup / size_bytes,
        "fused_max_cpb": fused_max / size_bytes,
        "fused_sum_cpb": fused_sum / size_bytes,
    }


def to_tsc(cpb_core):
    """Convert core cpb to TSC cpb using the measured core/TSC ratio."""
    return cpb_core * x86_costs.TSC_PER_CORE


# ---------------------------------------------------------------------------
# Reporting
# ---------------------------------------------------------------------------
def print_matrix(sizes, widths):
    print("Theoretical cpb matrix (core cycles / byte)")
    print("=" * 78)
    print("Fused floor = max(CTR, GHASH); serial floor = CTR + GHASH.")
    print("ghash_group is tied to the AES width, as the task requests.")
    print()
    hdr = ("%8s %8s %10s %10s %10s %10s %10s %10s"
           % ("size", "width", "CTR", "GHASH", "GHASHc", "setup", "max",
              "max(TSC)"))
    print(hdr)
    print("-" * len(hdr))
    for size in sizes:
        for w in widths:
            r = model(w, w, size)
            print("%8d %8d %10.4f %10.4f %10.4f %10.4f %10.4f %10.4f"
                  % (size, w, r["ctr_cpb"], r["ghash_cpb"],
                     r["ghash_compute_cpb"], r["setup_cpb"],
                     r["fused_max_cpb"], to_tsc(r["fused_max_cpb"])))
    print()


def print_shipped(sizes):
    print("Reference: shipped kernel configuration "
          "(aes_width=64, ghash_group=512)")
    print("-" * 78)
    hdr = ("%8s %10s %10s %10s %10s %10s %10s %10s"
           % ("size", "CTR", "GHASH", "GHASHc", "setup", "max", "sum",
              "max(TSC)"))
    print(hdr)
    print("-" * len(hdr))
    for size in sizes:
        r = model(64, 512, size)
        print("%8d %10.4f %10.4f %10.4f %10.4f %10.4f %10.4f %10.4f"
              % (size, r["ctr_cpb"], r["ghash_cpb"], r["ghash_compute_cpb"],
                 r["setup_cpb"], r["fused_max_cpb"], r["fused_sum_cpb"],
                 to_tsc(r["fused_max_cpb"])))
    print()


def print_breakdown(width, group):
    print("Instruction-level breakdown at aes_width=%d, ghash_group=%d"
          % (width, group))
    print("-" * 78)
    lanes = AES_LANES[width]
    n_blocks = group // 16
    regs = n_blocks // lanes
    clmul = group // 16
    loads = group // ZMM_BYTES
    print("  AES:      %d regs x (%d VAESENC + 1 VAESENCLAST) = %d AES ops"
          % (regs, AES_ROUNDS - 1, AES_ROUNDS * regs))
    print("            AES thr = %.2f core/op" % aes_thr(width))
    print("  counter:  %d x (VPSHUFB + VPADDD) + 1 broadcast" % (3 * regs))
    print("  GHASH:    %d x VPCLMULQDQ_ZMM + %d x PCLMULQDQ + 1 reduction"
          % (clmul, GHASH_MONT_REDUCE_CLMUL))
    print("            VPCLMULQDQ thr = %.2f core/op" % x86_costs.thr("VPCLMULQDQ"))
    print("            reduction = %.1f core cycles (calibrated)" % REDUCTION_CYCLES)
    print("  memory:   %d x 512-bit load + %d x 512-bit store + %d x VPSHUFB"
          % (loads, loads, loads))
    print("  per-group core cycles: CTR=%.1f  GHASH=%.1f"
          % (ctr_group_cycles(width, group), ghash_group_cycles(group)))
    print("  per-group cpb (core):  CTR=%.4f  GHASH=%.4f"
          % (ctr_group_cycles(width, group) / group,
             ghash_group_cycles(group) / group))
    print("  setup:    %.1f core cycles (H powers + key schedule)"
          % setup_cycles(group))
    print()


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("--widths", default="16,32,64",
                    help="comma-separated AES interleave widths in bytes")
    ap.add_argument("--sizes", default="8192,65536",
                    help="comma-separated message sizes in bytes")
    args = ap.parse_args(argv)

    widths = [int(w) for w in args.widths.split(",")]
    sizes = [int(s) for s in args.sizes.split(",")]

    print("AES-128-GCM floor model -- x86-64 / AMD Zen 4 (VAES + VPCLMULQDQ)")
    print("=" * 78)
    print("Host reference: 1 core cycle = %.4f TSC ticks "
          "(Ryzen 9 7945HX, measured)" % x86_costs.TSC_PER_CORE)
    print()
    print_breakdown(64, 512)
    print_matrix(sizes, widths)
    print_shipped(sizes)

    print("Task calibration check (shipped config, 64 KiB)")
    print("-" * 78)
    r = model(64, 512, 65536)
    ctr = to_tsc(r["ctr_cpb"])
    gh = to_tsc(r["ghash_compute_cpb"])
    print("  model CTR floor (64B/512B)  = %.4f TSC cpb   (task: ~0.13)" % ctr)
    print("  model GHASH floor (512B)    = %.4f TSC cpb   (task: 0.0814)" % gh)
    # The task's formula is 34 CLMUL; the code has 32 + 1 = 33.  Show both.
    n34 = (34 * x86_costs.thr("VPCLMULQDQ") + REDUCTION_CYCLES) / 512.0
    print("    with the task's 34 CLMUL   = %.4f TSC cpb" % to_tsc(n34))
    print("  model fused max (perfect)   = %.4f TSC cpb" % to_tsc(r["fused_max_cpb"]))
    print("  model fused sum (serial)    = %.4f TSC cpb" % to_tsc(r["fused_sum_cpb"]))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())

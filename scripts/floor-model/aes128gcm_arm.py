#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
aes128gcm_arm.py -- theoretical cycles/byte floor model for AES-128-GCM on
AArch64 (FEAT_AES + FEAT_PMULL).

What is modelled
----------------
The fused AArch64 kernel in ``src/arm/gcm_ce.c`` (and its standalone GHASH
companion ``src/arm/ghash_pmull.c``) is decomposed into its two independent
pipelines:

  1. AES-CTR  -- AES-128 encrypts the counter blocks.
       per 16-byte block: 10 x AESE + 9 x AESMC + 1 x EOR
       (rounds 0..8 are AESE then AESMC; round 9 is AESE then XOR the last
        round key -- exactly the chain in ``aes_ce_encrypt_vec`` /
        ``gcm_ce_encrypt4``.)

  2. GHASH    -- one reflected-Montgomery multiply per 16-byte block, using
     the precomputed powers [H^4, H^3, H^2, H] and a 4-block aggregation
     (``gcm_ce_fold8``).  Each ``gmul_hs`` is:
       clmul128   : 4 x PMULL (p00, p11, p01, p10) + 3 x EOR
       mont_reduce: 1 x PMULL + 3 x USHR + 4 x EOR
     => 5 x PMULL + 3 x USHR + 7 x EOR per block.

Both pipelines are independent, so they interleave: the V0-pipe work
(AESE/AESMC + PMULL) is the bottleneck and the V-pipe work (EOR/USHR) hides
under it.  The model therefore reports the V0-pipe throughput bound and the
dependency-chain (latency) bound, and takes the max.

Block widths
------------
The kernel processes 512-byte groups as four 128-byte sub-groups of eight
blocks.  The *interleave width* (how many AES chains are in flight at once)
sets how much of the AES latency is hidden.  The model is evaluated at
16 / 32 / 64 bytes (= 1 / 2 / 4 AES chains), matching the task's request.

Calibrated vs documented
------------------------
``arm_costs`` ships the ARM-documented throughput (AES/PMULL = 1/cycle on
Cortex-A76 and Neoverse N1).  Some public OpenSSL measurements on N1 imply an
effective 2/cycle for the crypto group.  Both are reported; the calibrated
column uses an explicit override and is labelled as such.

Copyright waived (CC0-1.0).
"""

from __future__ import annotations

import argparse
import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import arm_costs  # noqa: E402


# ---------------------------------------------------------------------------
# Static decomposition of the fused kernel (per 16-byte block)
# ---------------------------------------------------------------------------
# AES-128 round chain (see aes_ce_encrypt_vec / gcm_ce_encrypt4):
AES_ROUNDS = 10
N_AESE = 10          # 9 in the AESMC loop + 1 final
N_AESMC = 9          # rounds 0..8
N_EOR_AES = 1        # final round-key XOR

# GHASH reflected-Montgomery multiply (see aead_arm_gmul_hs):
N_PMULL = 5          # clmul128 (4) + mont_reduce (1)
N_USHR = 3           # mont_reduce shifts by 1, 2, 7
N_EOR_GHASH = 7      # clmul128 (3) + mont_reduce (4)

# GHASH aggregation: 4 blocks per reduction (gcm_ce_fold8 / ghash_pmull.c).
GHASH_AGGREGATION = 4


def block_cost(core, thr_override=None):
    """Return the per-16-byte-block cost model for a core."""
    lat_aese, thr_aese, _ = arm_costs.get(core, "AESE")
    lat_pmul, thr_pmul, _ = arm_costs.get(core, "PMULL")
    _, _, pipe_eor = arm_costs.get(core, "EOR")
    _, _, pipe_ushr = arm_costs.get(core, "USHR")

    # The crypto group shares one V0 pipe; a caller may override its rate to
    # match a measured machine.
    if thr_override is not None:
        thr_aese = thr_override
        thr_pmul = thr_override

    return {
        "core": core,
        "thr_override": thr_override,
        "lat_aese": lat_aese,
        "lat_pmul": lat_pmul,
        "thr_aese": thr_aese,
        "thr_pmul": thr_pmul,
        "n_aese": N_AESE,
        "n_aesmc": N_AESMC,
        "n_eor_aes": N_EOR_AES,
        "n_pmul": N_PMULL,
        "n_ushr": N_USHR,
        "n_eor_ghash": N_EOR_GHASH,
        "pipe_eor": pipe_eor,
        "pipe_ushr": pipe_ushr,
    }


def v0_per_block(c):
    """Instructions that occupy the single V0 pipe, per 16-byte block."""
    return c["n_aese"] + c["n_aesmc"] + c["n_pmul"]


def v_per_block(c):
    """Instructions that occupy the flexible V pipe, per 16-byte block."""
    return c["n_eor_aes"] + c["n_ushr"] + c["n_eor_ghash"]


def model_width(c, width_bytes):
    """Return the cycle / cpb breakdown for one interleave width."""
    if width_bytes % 16 != 0:
        raise ValueError("width must be a multiple of 16")
    blocks = width_bytes // 16

    v0 = v0_per_block(c)
    v = v_per_block(c)

    # --- throughput bound: V0 pipe is the shared bottleneck -------------
    thr_cycles = blocks * v0 / min(c["thr_aese"], c["thr_pmul"])

    # --- latency bound --------------------------------------------------
    # AES: `blocks` independent chains of 19 dependent crypto ops each.
    aes_chain = (c["n_aese"] + c["n_aesmc"]) * c["lat_aese"]
    aes_phase = max(aes_chain, blocks * (c["n_aese"] + c["n_aesmc"])
                    / c["thr_aese"])
    # GHASH: the X accumulator is serial across blocks; four blocks share one
    # reduction, so the chain advances one gmul_hs (clmul + mont) per group.
    ghash_chain = math.ceil(blocks / GHASH_AGGREGATION) * 2 * c["lat_pmul"]
    lat_cycles = aes_phase + ghash_chain

    cycles = max(thr_cycles, lat_cycles)
    return {
        "width": width_bytes,
        "blocks": blocks,
        "v0_per_block": v0,
        "v_per_block": v,
        "v0_total": blocks * v0,
        "thr_cycles": thr_cycles,
        "aes_chain": aes_chain,
        "aes_phase": aes_phase,
        "ghash_chain": ghash_chain,
        "lat_cycles": lat_cycles,
        "cycles": cycles,
        "cpb": cycles / width_bytes,
    }


def steady_state_cpb(c):
    """Asymptotic cpb once the latency is fully hidden (throughput bound)."""
    return v0_per_block(c) / 16.0 / min(c["thr_aese"], c["thr_pmul"])


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("--core", default=arm_costs.DEFAULT_CORE,
                    choices=arm_costs.CORES)
    ap.add_argument("--thr-override", type=float, default=None,
                    help="override the crypto-group throughput (instructions/"
                         "cycle); used for the calibrated column")
    ap.add_argument("--widths", default="16,32,64",
                    help="comma-separated interleave widths in bytes")
    args = ap.parse_args(argv)

    c = block_cost(args.core, args.thr_override)
    widths = [int(w) for w in args.widths.split(",")]

    label = args.core
    if args.thr_override is not None:
        label += " (crypto thr=%.2g/cycle, calibrated)" % args.thr_override

    print("AES-128-GCM floor model -- core: %s" % label)
    print("=" * 72)
    print("Per 16-byte block:")
    print("  AES-128 CTR : %d AESE + %d AESMC + %d EOR  "
          "(V0 ops: %d)" % (c["n_aese"], c["n_aesmc"], c["n_eor_aes"],
                            c["n_aese"] + c["n_aesmc"]))
    print("  GHASH PMULL : %d PMULL + %d USHR + %d EOR  "
          "(V0 ops: %d)" % (c["n_pmul"], c["n_ushr"], c["n_eor_ghash"],
                            c["n_pmul"]))
    print("  V0-pipe ops/block = %d   V-pipe ops/block = %d"
          % (v0_per_block(c), v_per_block(c)))
    print("  AESE latency=%d  PMULL latency=%d  AESE thr=%g  PMULL thr=%g"
          % (c["lat_aese"], c["lat_pmul"], c["thr_aese"], c["thr_pmul"]))
    print()
    print("Theoretical cpb matrix")
    print("-" * 72)
    hdr = ("%8s %7s %9s %10s %10s %10s %8s"
           % ("width", "blocks", "V0 ops", "thr_cycles", "lat_cycles",
              "cycles", "cpb"))
    print(hdr)
    print("-" * len(hdr))
    for w in widths:
        r = model_width(c, w)
        print("%8d %7d %9d %10.1f %10.1f %10.1f %8.3f"
              % (r["width"], r["blocks"], r["v0_total"], r["thr_cycles"],
                 r["lat_cycles"], r["cycles"], r["cpb"]))
    print("-" * len(hdr))
    print("Steady-state (throughput) floor: %.3f cpb" % steady_state_cpb(c))
    print()
    print("Latency breakdown at 16 bytes (latency-bound):")
    r16 = model_width(c, 16)
    print("  AES chain  = %d crypto ops x %d = %.0f cycles"
          % (r16["blocks"] * (c["n_aese"] + c["n_aesmc"]), c["lat_aese"],
             r16["aes_chain"]))
    print("  GHASH chain= ceil(%d/%d) x 2 x %d = %.0f cycles"
          % (r16["blocks"], GHASH_AGGREGATION, c["lat_pmul"],
             r16["ghash_chain"]))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())

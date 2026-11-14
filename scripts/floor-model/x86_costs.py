#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
x86_costs.py -- x86-64 instruction latency / throughput cost table.

Purpose
-------
A single, citable table of x86-64 instruction execution latency and throughput,
used as the input to the AES-128-GCM floor model in ``aes128gcm_x86.py``.

Definitions
-----------
* ``lat``  -- minimum latency seen by an instruction that depends on the result
              (execution latency, in **core clock cycles**).
* ``thr``  -- reciprocal throughput: the average number of core cycles per
              instruction when the instructions are independent.  ``0.5`` means
              two instructions per cycle.  (This matches Agner Fog's convention
              and uops.info's "Measured (loop)".)
* ``uops`` -- number of fused/unfused micro-ops the instruction decodes into.
* ``pipe`` -- the execution pipe(s) the instruction group occupies, using
              uops.info's Zen 4 port names (FP0..FP3, FP01 = FP0 or FP1, ...).

Microarchitecture
-----------------
The table is written for **AMD Zen 4** (Family 19h, Ryzen 9 7945HX), which is
the reference host of this repository.  Every row is tagged with the source it
came from; ``--sources`` prints the full citation list.

Sources
-------
* ``UOPS``  -- uops.info per-instruction pages, **AMD Zen 4** rows (measured
               with nanoBench on Zen 4, so they are not Intel-biased for these
               rows).  https://uops.info/
* ``AMDSOG``-- AMD Software Optimization Guide for the AMD Zen4
               Microarchitecture, doc 57647 rev 1.00 (Jan 2023), instruction
               latency spreadsheet.  Quoted row numbers via x86-64.net.
* ``AF``    -- Agner Fog, "The microarchitecture of Intel, AMD, and VIA CPUs"
               (23 May 2026), section 24 (Zen 4).  Used for the structural
               claim that a 512-bit operation occupies a 256-bit pipe for two
               cycles, and for the general measurement methodology.
* ``MEAS``  -- local micro-benchmark (``_bench_x86.c``) on the reference host:
               AMD Ryzen 9 7945HX (Zen 4), TSC constant at 2.495 GHz, minimum of
               11 runs, 3 s busy-wait warm-up.  Reported as TSC ticks and
               converted to core cycles with the measured add-chain reference.

Caveat (recorded, not hidden)
-----------------------------
uops.info's *computed-from-port-usage* throughput sometimes disagrees with its
own *measured* throughput on Zen 4 (a 512-bit instruction is 4 uops over 3
port groups, so the port model predicts 0.75 while the measurement gives 2.00).
This table uses the **measured** values, cross-checked against the local
micro-benchmark; where the two disagree, the local number is reported in the
``note`` and the disagreement is not hidden.

Copyright waived (CC0-1.0).
"""

from __future__ import annotations

# ---------------------------------------------------------------------------
# Source tags
# ---------------------------------------------------------------------------
SOURCES = {
    "UOPS": (
        "uops.info per-instruction pages, AMD Zen 4 rows "
        "(https://uops.info/html-instr/<MNEMONIC>.html).  Measured with "
        "nanoBench on Zen 4; latency operand 2->1 / 3->1, reciprocal "
        "throughput 'Measured (loop)'."
    ),
    "AMDSOG": (
        "AMD Software Optimization Guide for the AMD Zen4 Microarchitecture, "
        "doc 57647 rev 1.00 (Jan 2023), instruction-latency spreadsheet.  "
        "VPCLMULQDQ row 2052: reciprocal throughput 2 at every width."
    ),
    "AF": (
        "Agner Fog, 'The microarchitecture of Intel, AMD, and VIA CPUs: An "
        "optimization guide for assembly programmers and compiler makers', "
        "23 May 2026, section 24 (Zen 4).  Structural claim: a 512-bit "
        "operation uses two 256-bit pipes in the same cycle (or one pipe for "
        "two cycles), so 512-bit code does half as many operations per cycle."
    ),
    "MEAS": (
        "Local micro-benchmark x86_microbench.c on AMD Ryzen 9 7945HX "
        "(Zen 4), TSC 2.495 GHz constant, min of 11 runs, 3 s warm-up.  "
        "TSC figures converted with the measured add-chain reference (1 core "
        "cycle = 0.5494 TSC).  Independently corroborated by "
        "microbench_evidence.md in this directory (median of 3 runs, inline "
        "asm chains)."
    ),
}

# ---------------------------------------------------------------------------
# Cost table
# ---------------------------------------------------------------------------
# COST[mnemonic] = {
#   "group":  human readable group,
#   "lat":    latency in core cycles,
#   "thr":    reciprocal throughput in core cycles,
#   "uops":   micro-op count,
#   "pipe":   uops.info Zen 4 port usage,
#   "src":    source tag,
#   "note":   optional caveat / local measurement,
# }
COST = {
    # ---- AES-NI (128-bit) -------------------------------------------------
    "AESENC": {
        "group": "AES round (128-bit)",
        "lat": 4, "thr": 0.50, "uops": 1, "pipe": "FP0/1",
        "src": "UOPS/MEAS",
        "note": "MEAS lat=3.81 thr=0.47 core; UOPS Zen4 lat=4 thr=0.50.",
    },
    "AESENCLAST": {
        "group": "AES final round (128-bit)",
        "lat": 4, "thr": 0.50, "uops": 1, "pipe": "FP0/1",
        "src": "UOPS",
        "note": "Same unit as AESENC; uops.info lists the AES group together.",
    },
    "AESDEC": {
        "group": "AES round (128-bit, decryption)",
        "lat": 4, "thr": 0.50, "uops": 1, "pipe": "FP0/1",
        "src": "UOPS",
    },
    "AESDECLAST": {
        "group": "AES final round (128-bit, decryption)",
        "lat": 4, "thr": 0.50, "uops": 1, "pipe": "FP0/1",
        "src": "UOPS",
    },
    "AESIMC": {
        "group": "AES key schedule assist",
        "lat": 4, "thr": 0.50, "uops": 1, "pipe": "FP0/1",
        "src": "UOPS",
    },
    # ---- VAES (256-bit and 512-bit) ---------------------------------------
    "VAESENC_XMM": {
        "group": "AES round (VEX.128)",
        "lat": 4, "thr": 0.50, "uops": 1, "pipe": "FP0/1",
        "src": "UOPS/MEAS",
        "note": "VEX.128 form of AESENC when AVX is enabled.",
    },
    "VAESENC_YMM": {
        "group": "AES round (256-bit, 2 blocks)",
        "lat": 4, "thr": 0.50, "uops": 1, "pipe": "FP0/1",
        "src": "UOPS/MEAS",
        "note": "MEAS lat=3.81 thr=0.47 core; UOPS Zen4 lat=4 thr=0.50.",
    },
    "VAESENC_ZMM": {
        "group": "AES round (512-bit, 4 blocks)",
        "lat": 4, "thr": 1.00, "uops": 1, "pipe": "FP0/1",
        "src": "UOPS/MEAS/AMDSOG",
        "note": "MEAS lat=3.82 thr=0.96 core.  uops.info 'computed from port "
                "usage' says 0.50 but its own 'Measured (loop)' says 1.00; "
                "the measured value is used (AMD SOG agrees).",
    },
    "VAESENCLAST_ZMM": {
        "group": "AES final round (512-bit, 4 blocks)",
        "lat": 4, "thr": 1.00, "uops": 1, "pipe": "FP0/1",
        "src": "UOPS",
        "note": "Same unit as VAESENC_ZMM.",
    },
    # ---- Carry-less multiply ----------------------------------------------
    "PCLMULQDQ": {
        "group": "Carry-less multiply (128-bit)",
        "lat": 4, "thr": 2.00, "uops": 4, "pipe": "FP0/1/2/3",
        "src": "UOPS/MEAS",
        "note": "MEAS lat=3.81 thr=1.91 core.  4 uops; uops.info 'computed' "
                "0.75 vs 'measured' 2.00 -- measured used.",
    },
    "VPCLMULQDQ_YMM": {
        "group": "Carry-less multiply (256-bit)",
        "lat": 4, "thr": 2.00, "uops": 4, "pipe": "FP0/1/2/3",
        "src": "UOPS/AMDSOG",
    },
    "VPCLMULQDQ_ZMM": {
        "group": "Carry-less multiply (512-bit, 4 lanes)",
        "lat": 4, "thr": 2.00, "uops": 4, "pipe": "FP0/1/2/3",
        "src": "UOPS/MEAS/AMDSOG",
        "note": "MEAS lat=3.85 thr=2.12 core (xor-accumulate form).  AMD SOG "
                "57647 row 2052 gives reciprocal throughput 2.",
    },
    # ---- GFNI -------------------------------------------------------------
    "GF2P8AFFINEQB": {
        "group": "GFNI affine transform (GF(2^8))",
        "lat": 3, "thr": 1.00, "uops": 1, "pipe": "FP0/1",
        "src": "UOPS",
        "note": "512-bit form is VGF2P8AFFINEQB; uops.info Zen4 lat=3, "
                "'computed' 0.50 vs 'measured' 1.00 -- measured used.",
    },
    "VGF2P8AFFINEQB": {
        "group": "GFNI affine transform (512-bit)",
        "lat": 3, "thr": 1.00, "uops": 1, "pipe": "FP0/1",
        "src": "UOPS",
    },
    # ---- Logic ------------------------------------------------------------
    "VPXORD": {
        "group": "Vector XOR (512-bit)",
        "lat": 1, "thr": 0.50, "uops": 1, "pipe": "FP0/1/2/3",
        "src": "UOPS",
        "note": "uops.info Zen4 'computed' 0.25 vs 'measured' 0.50.",
    },
    "VPADDD": {
        "group": "Vector dword add (512-bit)",
        "lat": 1, "thr": 0.50, "uops": 1, "pipe": "FP0/1/2/3",
        "src": "UOPS",
    },
    "VPSHUFB": {
        "group": "Vector byte shuffle (512-bit)",
        "lat": 1, "thr": 0.50, "uops": 1, "pipe": "FP1/2",
        "src": "UOPS",
    },
    "VPSLLD": {
        "group": "Vector dword shift left (512-bit)",
        "lat": 1, "thr": 1.00, "uops": 1, "pipe": "FP0/1/2/3",
        "src": "UOPS",
    },
    "VPSRLD": {
        "group": "Vector dword shift right (512-bit)",
        "lat": 1, "thr": 1.00, "uops": 1, "pipe": "FP0/1/2/3",
        "src": "UOPS",
    },
    # ---- Data movement ----------------------------------------------------
    "VMOVDQU64_LOAD": {
        "group": "512-bit unaligned load",
        "lat": 11, "thr": 1.00, "uops": 1, "pipe": "load",
        "src": "UOPS",
        "note": "Zen4 memory latency <=11 core; measured throughput 1.00.",
    },
    "VMOVDQU64_STORE": {
        "group": "512-bit unaligned store",
        "lat": 0, "thr": 0.50, "uops": 1, "pipe": "store",
        "src": "UOPS",
    },
    "VEXTRACTI32X4": {
        "group": "Extract 128-bit lane (512-bit)",
        "lat": 1, "thr": 0.50, "uops": 1, "pipe": "FP1/2",
        "src": "UOPS",
    },
    "VINSERTI32X4": {
        "group": "Insert 128-bit lane (512-bit)",
        "lat": 1, "thr": 0.50, "uops": 1, "pipe": "FP1/2",
        "src": "UOPS",
    },
    "VBROADCASTI32X4": {
        "group": "Broadcast 128-bit (512-bit)",
        "lat": 1, "thr": 0.50, "uops": 1, "pipe": "FP0/1/2/3",
        "src": "UOPS",
    },
    # ---- Timing -----------------------------------------------------------
    "RDTSC": {
        "group": "Time-stamp counter read",
        "lat": 0, "thr": 0.0, "uops": 0, "pipe": "-",
        "src": "MEAS",
        "note": "Not a core-cycle cost: measured 25-37 TSC ticks of overhead "
                "on the reference host.  Exposed so callers can charge the "
                "harness, not the kernel.",
    },
}

# Aliases used by the model.
ALIASES = {
    "VAESENC": "VAESENC_ZMM",
    "VAESENCLAST": "VAESENCLAST_ZMM",
    "VPCLMULQDQ": "VPCLMULQDQ_ZMM",
    "GF2P8AFFINEQB_ZMM": "VGF2P8AFFINEQB",
    "VMOVDQU_LOAD": "VMOVDQU64_LOAD",
    "VMOVDQU_STORE": "VMOVDQU64_STORE",
}

# Measured core/TSC ratio on the reference host (see MEAS above).
# 1 core cycle = 0.5494 TSC ticks  ->  1 TSC tick = 1.820 core cycles.
TSC_PER_CORE = 0.5494
CORE_PER_TSC = 1.0 / TSC_PER_CORE

DEFAULT_CORE = "zen4"


def get(mnemonic):
    """Return (latency, throughput, uops, pipe) for a mnemonic."""
    key = ALIASES.get(mnemonic, mnemonic)
    if key not in COST:
        raise KeyError("unknown mnemonic %r" % mnemonic)
    entry = COST[key]
    return entry["lat"], entry["thr"], entry["uops"], entry["pipe"]


def thr(mnemonic):
    """Reciprocal throughput of a mnemonic, resolving aliases."""
    key = ALIASES.get(mnemonic, mnemonic)
    if key not in COST:
        raise KeyError("unknown mnemonic %r" % mnemonic)
    return COST[key]["thr"]


def iter_table():
    for mnem in sorted(COST):
        yield mnem, COST[mnem]


# ---------------------------------------------------------------------------
# CLI
# ---------------------------------------------------------------------------
def main(argv=None):
    import argparse

    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("--sources", action="store_true",
                    help="print the full source list and exit")
    ap.add_argument("--check", action="store_true",
                    help="print the key instructions used by the GCM model")
    args = ap.parse_args(argv)

    if args.sources:
        print("Sources:")
        for tag in ("UOPS", "AMDSOG", "AF", "MEAS"):
            print("  [%s] %s" % (tag, SOURCES[tag]))
        return 0

    if args.check:
        keys = ["AESENC", "VAESENC_XMM", "VAESENC_YMM", "VAESENC_ZMM",
                "PCLMULQDQ", "VPCLMULQDQ_YMM", "VPCLMULQDQ_ZMM",
                "GF2P8AFFINEQB", "VPXORD", "VPSHUFB", "VPADDD",
                "VMOVDQU64_LOAD", "VMOVDQU64_STORE", "RDTSC"]
        hdr = "%-18s %6s %8s %6s %-14s %s" % (
            "MNEMONIC", "LAT", "THR", "UOPS", "PIPE", "SRC")
        print(hdr)
        print("-" * len(hdr))
        for k in keys:
            e = COST[k]
            print("%-18s %6d %8.2f %6d %-14s %s"
                  % (k, e["lat"], e["thr"], e["uops"], e["pipe"], e["src"]))
        print("\n1 core cycle = %.4f TSC ticks (reference host)" % TSC_PER_CORE)
        return 0

    hdr = ("%-18s %-40s %6s %8s %6s %-14s %s"
           % ("MNEMONIC", "GROUP", "LAT", "THR", "UOPS", "PIPE", "SRC"))
    print(hdr)
    print("-" * len(hdr))
    for mnem, e in iter_table():
        print("%-18s %-40s %6d %8.2f %6d %-14s %s"
              % (mnem, e["group"], e["lat"], e["thr"], e["uops"], e["pipe"],
                 e["src"]))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())

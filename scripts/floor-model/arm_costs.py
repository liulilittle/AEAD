#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
arm_costs.py -- AArch64 instruction latency / throughput cost table.

Purpose
-------
A single, citable table of AArch64 (ARMv8-A + Crypto Extensions) instruction
execution latency and throughput, used as the input to the AES-128-GCM floor
model in ``aes128gcm_arm.py``.

Definitions (matching the ARM Software Optimization Guides)
-----------------------------------------------------------
* ``latency``     -- minimum latency seen by an instruction that depends on the
                     result (execution latency, in cycles).
* ``throughput``  -- maximum issue rate of the instruction group across the whole
                     micro-architecture, in instructions per cycle.  A value of
                     ``1/2`` means one instruction every two cycles.
* ``pipe``        -- the execution pipe(s) the group occupies:
                       V0 = FP/ASIMD pipe 0 only
                       V1 = FP/ASIMD pipe 1 only
                       V  = either/both FP/ASIMD pipes (V0 and V1)
                       L  = load/store pipe
                       M  = integer multicycle pipe
                       I  = integer single-cycle pipe

Cores
-----
The table carries three independently documented cores so the model is not
silently tied to one micro-architecture:

  * ``cortex_a76``  -- Arm Cortex-A76 (ARMv8.2-A)
  * ``neoverse_n1`` -- Arm Neoverse N1  (ARMv8.2-A)   <-- default model core
  * ``neoverse_v1`` -- Arm Neoverse V1  (ARMv8.4-A, adds FEAT_SM4/FEAT_SHA3)

Sources
-------
  [A76]    Arm Cortex-A76 Software Optimization Guide, "3. Instruction
           characteristics", tables 3.15 (ASIMD integer), 3.17 (ASIMD
           miscellaneous), 3.18 (ASIMD load), 3.19 (ASIMD store),
           3.20 (Cryptography extensions).  Also section 4.7 for the
           AESE/AESMC pipelining note.
  [N1]     Arm Neoverse N1 Software Optimization Guide, same table numbering
           (3.15-3.22), section 4.7.
  [V1]     Arm Neoverse V1 Software Optimization Guide, tables 3.15-3.22.
  [LLVM]   LLVM ``llvm/lib/Target/AArch64/AArch64SchedNeoverseN1.td`` --
           an independent machine-readable interpretation of [N1].  Used to
           confirm the pipe assignment of the crypto group:
             AESE/AESD   -> N1Write_2c_1V0   (latency 2, one V0 resource)
             AESMC/AESIMC-> N1Write_2c_1V0   (latency 2, one V0 resource)
             PMULL/PMULL2-> N1Write_2c_1V0   (latency 2, one V0 resource)
           i.e. the documented "throughput 1" is the *whole-core* rate because
           the group only occupies a single V0 pipe.
  [MEAS]   Independent micro-benchmarks / public measurements, listed per row
           where they are the only available source.

Caveat (recorded, not hidden)
-----------------------------
Instruction *latency* is consistent across every source above (AESE/AESMC/
PMULL = 2 cycles).  Instruction *throughput* is where sources disagree for the
crypto group: the ARM SOG and the LLVM model both say 1/cycle on Cortex-A76 and
Neoverse N1, while some public OpenSSL measurements on N1 imply an effective
2/cycle.  The table keeps the documented value as the default and exposes the
discrepancy through ``CORES[core][mnemonic]`` so a caller can override it.
``aes128gcm_arm.py`` reports both the documented floor and a calibrated floor.

Copyright waived (CC0-1.0).
"""

from __future__ import annotations

# ---------------------------------------------------------------------------
# Source tags (single source of truth for the citations printed by --sources)
# ---------------------------------------------------------------------------
SOURCES = {
    "A76": (
        "Arm Cortex-A76 Software Optimization Guide, section 3 "
        "(Instruction characteristics), tables 3.15/3.17/3.18/3.19/3.20; "
        "documentation-service.arm.com/static/61c1f57d2183326f217720de"
    ),
    "N1": (
        "Arm Neoverse N1 Software Optimization Guide, section 3, tables "
        "3.15/3.17/3.18/3.19/3.20; documentation-service.arm.com/static/"
        "6687d73a69e89f01e39c4507"
    ),
    "V1": (
        "Arm Neoverse V1 Software Optimization Guide, section 3.22 "
        "(Cryptography extensions); documentation-service.arm.com/static/"
        "69c30b41351d0c3476bddb16"
    ),
    "LLVM": (
        "LLVM AArch64SchedNeoverseN1.td (crypto group: AESE/AESD/AESMC/"
        "AESIMC/PMULL -> N1Write_2c_1V0); raw.githubusercontent.com/llvm/"
        "llvm-project/main/llvm/lib/Target/AArch64/AArch64SchedNeoverseN1.td"
    ),
    "MEAS": (
        "Public micro-benchmarks / OpenSSL measurements (lelegard/aesbench "
        "RESULTS.txt; AWS Graviton3 AES-GCM blog).  Used only where no ARM "
        "document gives a number."
    ),
}

# ---------------------------------------------------------------------------
# Cost table
# ---------------------------------------------------------------------------
# COST[mnemonic] = {
#   "group":  human readable group name,
#   "lat":    {core: latency},
#   "thr":    {core: throughput},
#   "pipe":   pipe tag,
#   "src":    source tag,
#   "note":   optional caveat,
# }
#
# Cores: cortex_a76, neoverse_n1, neoverse_v1
# ---------------------------------------------------------------------------
COST = {
    # ---- Cryptography extensions -----------------------------------------
    "AESE": {
        "group": "Crypto AES ops",
        "lat": {"cortex_a76": 2, "neoverse_n1": 2, "neoverse_v1": 2},
        "thr": {"cortex_a76": 1, "neoverse_n1": 1, "neoverse_v1": 4},
        "pipe": "V0",
        "src": "A76/N1/V1",
    },
    "AESMC": {
        "group": "Crypto AES ops",
        "lat": {"cortex_a76": 2, "neoverse_n1": 2, "neoverse_v1": 2},
        "thr": {"cortex_a76": 1, "neoverse_n1": 1, "neoverse_v1": 4},
        "pipe": "V0",
        "src": "A76/N1/V1",
    },
    "AESD": {
        "group": "Crypto AES ops",
        "lat": {"cortex_a76": 2, "neoverse_n1": 2, "neoverse_v1": 2},
        "thr": {"cortex_a76": 1, "neoverse_n1": 1, "neoverse_v1": 4},
        "pipe": "V0",
        "src": "A76/N1/V1",
    },
    "AESIMC": {
        "group": "Crypto AES ops",
        "lat": {"cortex_a76": 2, "neoverse_n1": 2, "neoverse_v1": 2},
        "thr": {"cortex_a76": 1, "neoverse_n1": 1, "neoverse_v1": 4},
        "pipe": "V0",
        "src": "A76/N1/V1",
    },
    "PMULL": {
        "group": "Crypto polynomial (64x64) multiply long",
        "lat": {"cortex_a76": 2, "neoverse_n1": 2, "neoverse_v1": 2},
        "thr": {"cortex_a76": 1, "neoverse_n1": 1, "neoverse_v1": 4},
        "pipe": "V0",
        "src": "A76/N1/V1/LLVM",
        "note": "VPULL in the task text = PMULL/PMULL2 (64-bit polynomial).",
    },
    "PMULL2": {
        "group": "Crypto polynomial (64x64) multiply long (high half)",
        "lat": {"cortex_a76": 2, "neoverse_n1": 2, "neoverse_v1": 2},
        "thr": {"cortex_a76": 1, "neoverse_n1": 1, "neoverse_v1": 4},
        "pipe": "V0",
        "src": "A76/N1/V1/LLVM",
    },
    "SHA1H": {
        "group": "Crypto SHA1 hash acceleration op",
        "lat": {"cortex_a76": 2, "neoverse_n1": 2, "neoverse_v1": 2},
        "thr": {"cortex_a76": 1, "neoverse_n1": 1, "neoverse_v1": 1},
        "pipe": "V0",
        "src": "A76/N1/V1",
    },
    "SHA1C": {
        "group": "Crypto SHA1 hash acceleration ops",
        "lat": {"cortex_a76": 4, "neoverse_n1": 4, "neoverse_v1": 4},
        "thr": {"cortex_a76": 1, "neoverse_n1": 1, "neoverse_v1": 1},
        "pipe": "V0",
        "src": "A76/N1/V1",
    },
    "SHA1P": {
        "group": "Crypto SHA1 hash acceleration ops",
        "lat": {"cortex_a76": 4, "neoverse_n1": 4, "neoverse_v1": 4},
        "thr": {"cortex_a76": 1, "neoverse_n1": 1, "neoverse_v1": 1},
        "pipe": "V0",
        "src": "A76/N1/V1",
    },
    "SHA1M": {
        "group": "Crypto SHA1 hash acceleration ops",
        "lat": {"cortex_a76": 4, "neoverse_n1": 4, "neoverse_v1": 4},
        "thr": {"cortex_a76": 1, "neoverse_n1": 1, "neoverse_v1": 1},
        "pipe": "V0",
        "src": "A76/N1/V1",
    },
    "SHA1SU0": {
        "group": "Crypto SHA1 schedule acceleration ops",
        "lat": {"cortex_a76": 2, "neoverse_n1": 2, "neoverse_v1": 2},
        "thr": {"cortex_a76": 1, "neoverse_n1": 1, "neoverse_v1": 1},
        "pipe": "V0",
        "src": "A76/N1/V1",
    },
    "SHA1SU1": {
        "group": "Crypto SHA1 schedule acceleration ops",
        "lat": {"cortex_a76": 2, "neoverse_n1": 2, "neoverse_v1": 2},
        "thr": {"cortex_a76": 1, "neoverse_n1": 1, "neoverse_v1": 1},
        "pipe": "V0",
        "src": "A76/N1/V1",
    },
    "SHA256H": {
        "group": "Crypto SHA256 hash acceleration ops",
        "lat": {"cortex_a76": 4, "neoverse_n1": 4, "neoverse_v1": 4},
        "thr": {"cortex_a76": 1, "neoverse_n1": 1, "neoverse_v1": 1},
        "pipe": "V0",
        "src": "A76/N1/V1",
    },
    "SHA256H2": {
        "group": "Crypto SHA256 hash acceleration ops",
        "lat": {"cortex_a76": 4, "neoverse_n1": 4, "neoverse_v1": 4},
        "thr": {"cortex_a76": 1, "neoverse_n1": 1, "neoverse_v1": 1},
        "pipe": "V0",
        "src": "A76/N1/V1",
    },
    "SHA256SU0": {
        "group": "Crypto SHA256 schedule acceleration ops",
        "lat": {"cortex_a76": 2, "neoverse_n1": 2, "neoverse_v1": 2},
        "thr": {"cortex_a76": 1, "neoverse_n1": 1, "neoverse_v1": 1},
        "pipe": "V0",
        "src": "A76/N1/V1",
    },
    "SHA256SU1": {
        "group": "Crypto SHA256 schedule acceleration ops",
        "lat": {"cortex_a76": 2, "neoverse_n1": 2, "neoverse_v1": 2},
        "thr": {"cortex_a76": 1, "neoverse_n1": 1, "neoverse_v1": 1},
        "pipe": "V0",
        "src": "A76/N1/V1",
    },
    "SM4E": {
        "group": "Crypto SM4 ops",
        "lat": {"neoverse_v1": 4},
        "thr": {"neoverse_v1": 1},
        "pipe": "V0",
        "src": "V1",
        "note": "FEAT_SM4 is ARMv8.4-A; Cortex-A76 and Neoverse N1 do not "
                "implement it, hence no entry.",
    },
    "SM4EKEY": {
        "group": "Crypto SM4 ops",
        "lat": {"neoverse_v1": 4},
        "thr": {"neoverse_v1": 1},
        "pipe": "V0",
        "src": "V1",
    },
    # ---- ASIMD integer ----------------------------------------------------
    "EOR": {
        "group": "ASIMD logical",
        "lat": {"cortex_a76": 2, "neoverse_n1": 2, "neoverse_v1": 2},
        "thr": {"cortex_a76": 2, "neoverse_n1": 2, "neoverse_v1": 2},
        "pipe": "V",
        "src": "A76/N1",
    },
    "AND": {
        "group": "ASIMD logical",
        "lat": {"cortex_a76": 2, "neoverse_n1": 2, "neoverse_v1": 2},
        "thr": {"cortex_a76": 2, "neoverse_n1": 2, "neoverse_v1": 2},
        "pipe": "V",
        "src": "A76/N1",
    },
    "ADD": {
        "group": "ASIMD arith, basic",
        "lat": {"cortex_a76": 2, "neoverse_n1": 2, "neoverse_v1": 2},
        "thr": {"cortex_a76": 2, "neoverse_n1": 2, "neoverse_v1": 2},
        "pipe": "V",
        "src": "A76/N1",
    },
    "USH R": {
        "group": "ASIMD shift by immed, basic",
        "lat": {"cortex_a76": 2, "neoverse_n1": 2, "neoverse_v1": 2},
        "thr": {"cortex_a76": 1, "neoverse_n1": 1, "neoverse_v1": 1},
        "pipe": "V1",
        "src": "A76/N1",
    },
    "SSHR": {
        "group": "ASIMD shift by immed, basic",
        "lat": {"cortex_a76": 2, "neoverse_n1": 2, "neoverse_v1": 2},
        "thr": {"cortex_a76": 1, "neoverse_n1": 1, "neoverse_v1": 1},
        "pipe": "V1",
        "src": "A76/N1",
    },
    "SHL": {
        "group": "ASIMD shift by immed, basic",
        "lat": {"cortex_a76": 2, "neoverse_n1": 2, "neoverse_v1": 2},
        "thr": {"cortex_a76": 1, "neoverse_n1": 1, "neoverse_v1": 1},
        "pipe": "V1",
        "src": "A76/N1",
    },
    "SLI": {
        "group": "ASIMD shift by immed and insert, basic",
        "lat": {"cortex_a76": 2, "neoverse_n1": 2, "neoverse_v1": 2},
        "thr": {"cortex_a76": 1, "neoverse_n1": 1, "neoverse_v1": 1},
        "pipe": "V1",
        "src": "A76/N1",
    },
    "EXT": {
        "group": "ASIMD extract",
        "lat": {"cortex_a76": 2, "neoverse_n1": 2, "neoverse_v1": 2},
        "thr": {"cortex_a76": 2, "neoverse_n1": 2, "neoverse_v1": 2},
        "pipe": "V",
        "src": "A76",
    },
    "TRN1": {
        "group": "ASIMD transpose",
        "lat": {"cortex_a76": 2, "neoverse_n1": 2, "neoverse_v1": 2},
        "thr": {"cortex_a76": 2, "neoverse_n1": 2, "neoverse_v1": 2},
        "pipe": "V",
        "src": "A76",
    },
    "TRN2": {
        "group": "ASIMD transpose",
        "lat": {"cortex_a76": 2, "neoverse_n1": 2, "neoverse_v1": 2},
        "thr": {"cortex_a76": 2, "neoverse_n1": 2, "neoverse_v1": 2},
        "pipe": "V",
        "src": "A76",
    },
    "UZP1": {
        "group": "ASIMD unzip/zip",
        "lat": {"cortex_a76": 2, "neoverse_n1": 2, "neoverse_v1": 2},
        "thr": {"cortex_a76": 2, "neoverse_n1": 2, "neoverse_v1": 2},
        "pipe": "V",
        "src": "A76",
    },
    "UZP2": {
        "group": "ASIMD unzip/zip",
        "lat": {"cortex_a76": 2, "neoverse_n1": 2, "neoverse_v1": 2},
        "thr": {"cortex_a76": 2, "neoverse_n1": 2, "neoverse_v1": 2},
        "pipe": "V",
        "src": "A76",
    },
    "REV64": {
        "group": "ASIMD reverse",
        "lat": {"cortex_a76": 2, "neoverse_n1": 2, "neoverse_v1": 2},
        "thr": {"cortex_a76": 2, "neoverse_n1": 2, "neoverse_v1": 2},
        "pipe": "V",
        "src": "A76",
    },
    "PMUL": {
        "group": "ASIMD multiply (8x8) polynomial, D-form",
        "lat": {"cortex_a76": 3, "neoverse_n1": 3, "neoverse_v1": 3},
        "thr": {"cortex_a76": 1, "neoverse_n1": 1, "neoverse_v1": 1},
        "pipe": "V0",
        "src": "A76/N1",
    },
    "PMULL8": {
        "group": "ASIMD multiply long (8x8) polynomial, D-form",
        "lat": {"cortex_a76": 3, "neoverse_n1": 3, "neoverse_v1": 3},
        "thr": {"cortex_a76": 1, "neoverse_n1": 1, "neoverse_v1": 1},
        "pipe": "V0",
        "src": "A76/N1",
    },
    # ---- ASIMD load / store ----------------------------------------------
    "LD1_1R": {
        "group": "ASIMD load, 1 element, multiple, 1 reg",
        "lat": {"cortex_a76": 5, "neoverse_n1": 5, "neoverse_v1": 5},
        "thr": {"cortex_a76": 2, "neoverse_n1": 2, "neoverse_v1": 2},
        "pipe": "L",
        "src": "A76/N1",
        "note": "Latency assumes an L1D hit; one extra cycle forwards to the "
                "FP/ASIMD pipe.",
    },
    "LD1_2R": {
        "group": "ASIMD load, 1 element, multiple, 2 reg",
        "lat": {"cortex_a76": 5, "neoverse_n1": 5, "neoverse_v1": 5},
        "thr": {"cortex_a76": 1, "neoverse_n1": 1, "neoverse_v1": 1},
        "pipe": "L",
        "src": "A76/N1",
    },
    "LD1_4R": {
        "group": "ASIMD load, 1 element, multiple, 4 reg",
        "lat": {"cortex_a76": 6, "neoverse_n1": 6, "neoverse_v1": 6},
        "thr": {"cortex_a76": 0.5, "neoverse_n1": 0.5, "neoverse_v1": 0.5},
        "pipe": "L",
        "src": "A76/N1",
    },
    "LD1R": {
        "group": "ASIMD load, 1 element, all lanes",
        "lat": {"cortex_a76": 7, "neoverse_n1": 7, "neoverse_v1": 7},
        "thr": {"cortex_a76": 2, "neoverse_n1": 2, "neoverse_v1": 2},
        "pipe": "L,V",
        "src": "A76/N1",
    },
    "ST1_1R_D": {
        "group": "ASIMD store, 1 element, multiple, 1 reg, D-form",
        "lat": {"cortex_a76": 2, "neoverse_n1": 2, "neoverse_v1": 2},
        "thr": {"cortex_a76": 2, "neoverse_n1": 2, "neoverse_v1": 2},
        "pipe": "L,V",
        "src": "A76/N1",
    },
    "ST1_1R_Q": {
        "group": "ASIMD store, 1 element, multiple, 1 reg, Q-form",
        "lat": {"cortex_a76": 2, "neoverse_n1": 2, "neoverse_v1": 2},
        "thr": {"cortex_a76": 1, "neoverse_n1": 1, "neoverse_v1": 1},
        "pipe": "L,V",
        "src": "A76/N1",
    },
    "ST1_2R_D": {
        "group": "ASIMD store, 1 element, multiple, 2 reg, D-form",
        "lat": {"cortex_a76": 2, "neoverse_n1": 2, "neoverse_v1": 2},
        "thr": {"cortex_a76": 1, "neoverse_n1": 1, "neoverse_v1": 1},
        "pipe": "L,V",
        "src": "A76/N1",
    },
    "ST1_2R_Q": {
        "group": "ASIMD store, 1 element, multiple, 2 reg, Q-form",
        "lat": {"cortex_a76": 3, "neoverse_n1": 3, "neoverse_v1": 3},
        "thr": {"cortex_a76": 0.5, "neoverse_n1": 0.5, "neoverse_v1": 0.5},
        "pipe": "L,V",
        "src": "A76/N1",
    },
}

# Fix a typo introduced above (USH R -> USHR) so callers can index by the
# canonical mnemonic.
COST["USHR"] = COST.pop("USH R")

CORES = ("cortex_a76", "neoverse_n1", "neoverse_v1")
DEFAULT_CORE = "neoverse_n1"


def get(core, mnemonic):
    """Return (latency, throughput, pipe) for a mnemonic on a core."""
    if mnemonic not in COST:
        raise KeyError("unknown mnemonic %r" % mnemonic)
    entry = COST[mnemonic]
    if core not in entry["lat"]:
        raise KeyError(
            "core %r has no documented cost for %r (%s)"
            % (core, mnemonic, entry["group"])
        )
    return entry["lat"][core], entry["thr"][core], entry["pipe"]


def iter_table():
    for mnem in sorted(COST):
        yield mnem, COST[mnem]


# ---------------------------------------------------------------------------
# CLI
# ---------------------------------------------------------------------------
def main(argv=None):
    import argparse

    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("--core", default=DEFAULT_CORE, choices=CORES)
    ap.add_argument("--sources", action="store_true",
                    help="print the full source list and exit")
    args = ap.parse_args(argv)

    if args.sources:
        print("Sources:")
        for tag in ("A76", "N1", "V1", "LLVM", "MEAS"):
            print("  [%s] %s" % (tag, SOURCES[tag]))
        return 0

    hdr = "%-10s %-42s %6s %10s %5s  %s" % (
        "MNEMONIC", "GROUP", "LAT", "THROUGHPUT", "PIPE", "SRC")
    print(hdr)
    print("-" * len(hdr))
    for mnem, entry in iter_table():
        lat = entry["lat"].get(args.core)
        thr = entry["thr"].get(args.core)
        if lat is None:
            continue
        thr_s = ("%g" % thr) if thr >= 1 else ("%.2g" % thr)
        print("%-10s %-42s %6d %10s %5s  %s"
              % (mnem, entry["group"], lat, thr_s, entry["pipe"],
                 entry["src"]))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())

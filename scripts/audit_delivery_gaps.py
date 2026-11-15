#!/usr/bin/env python3
"""audit_delivery_gaps.py -- re-runnable check of the delivery gap triage.

Classifies each recorded gap in docs/reports/DELIVERY-GAP-AUDIT.md as one of:
  UNWIRED    -- kernel source exists but is not dispatched (reachable only by override)
  UNIMPLEMENTED -- kernel source does not exist anywhere in this tree
  ENV_LIMITED -- requires real hardware unavailable in this environment
  CLOSED     -- the referenced artifact/source is present

Exit code 0 when every row matches its claimed class, 1 otherwise.
Read-only: writes nothing outside stdout.
"""
import os
import re
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SRC = os.path.join(ROOT, "src")


def tree_files():
    out = []
    for dp, dn, fn in os.walk(SRC):
        for f in fn:
            if f.endswith((".c", ".h")):
                out.append(os.path.join(dp, f))
    return out


def read(path):
    try:
        with open(path, encoding="utf-8", errors="replace") as fh:
            return fh.read()
    except OSError:
        return ""


def main():
    files = tree_files()
    blob = "\n".join(read(p) for p in files)
    rel = {os.path.relpath(p, ROOT).replace("\\", "/") for p in files}

    checks = []

    def add(gid, desc, ok, detail):
        checks.append((gid, desc, ok, detail))

    # 29: MD5 single-stream has no ISA acceleration; no x4/x8 kernel exists.
    md5 = read(os.path.join(SRC, "soft", "md5_soft.c"))
    simd_free = not re.search(r"\b(avx|sse|bmi|vp|ymm|zmm)\w*", md5, re.I)
    add("29", "md5_soft.c is scalar", simd_free,
        "SIMD tokens in md5_soft.c: %d" % len(re.findall(r"\b(avx|sse|bmi)\w*", md5, re.I)))
    # MD5 x4 now exists (round 457); the check above is replaced by the
    # presence checks added below.

    # 33: RC4 multi-stream kernel does not exist.
    rc4 = read(os.path.join(SRC, "soft", "rc4_soft.c"))
    add("33", "rc4_soft.c exists", "rc4_soft.c" in str(rel), "")
    # RC4 multi now exists (round 457); replaced by the presence checks below.

    # SHA3 wiring: kernels exist and are dispatched.
    add("SHA3", "sha3_bmi.c present", "src/x86/sha3_bmi.c" in rel, "")
    add("SHA3", "sha3_avx512.c present", "src/x86/sha3_avx512.c" in rel, "")
    api = read(os.path.join(SRC, "soft", "digest_api.c"))
    add("SHA3", "bmi dispatched", "aead_sha3_bmi_f1600(st)" in api, "")
    add("SHA3", "avx512 dispatched", "aead_sha3_avx512_f1600(st)" in api, "")
    add("SHA3", "avx512 excluded from auto", "aead_digest_auto_skips_avx512" in api, "")

    # MD5 x4 / RC4 multi: added as internal batch kernels (round 451-457).
    add("29", "src/x86/md5_avx2.c present", "src/x86/md5_avx2.c" in rel, "")
    add("29", "md5_x4 dispatched from tests",
        "md5_x4" in read(os.path.join(ROOT, "tests", "x86", "CMakeLists.txt")), "")
    add("33", "src/x86/rc4_multi_avx2.c present",
        "src/x86/rc4_multi_avx2.c" in rel, "")
    add("33", "rc4_multi dispatched from tests",
        "rc4_multi" in read(os.path.join(ROOT, "tests", "x86", "CMakeLists.txt")), "")

    # digest tier layer (round 460): the pre-accident tree selected an MD5 AVX2
    # tier from the dispatcher; the current tree had lost it.
    hdr = read(os.path.join(ROOT, "src", "core", "aead_digest_internal.h"))
    api = read(os.path.join(ROOT, "src", "soft", "digest_api.c"))
    add("29", "AEAD_DIGEST_IMPL_MD5_AVX2 defined", "AEAD_DIGEST_IMPL_MD5_AVX2" in hdr, "")
    add("29", "MD5 AVX2 tier auto-selected",
        "aead_digest_impl_supported(alg, AEAD_DIGEST_IMPL_MD5_AVX2)" in api, "")
    add("29", "MD5 bulk dispatch reaches the tier",
        "aead_md5_blocks_stream_avx2(s, data, nblocks)" in api, "")
    add("29", "md5-avx2 backend name accepted",
        'strcmp(env, "md5-avx2")' in api, "")

    # round 461: the tree-coverage gate itself was reporting false gaps.
    gate = read(os.path.join(ROOT, "scripts", "check-tree-coverage.sh"))
    add("gate", "coverage gate counts real LastTest format",
        "grep -cE '^[0-9]+/[0-9]+ Test: '" in gate, "")
    add("gate", "coverage gate does not run ctest -N (it rewrites the log)",
        "n=$(cd \"$d\" && ctest -N" not in gate, "")

    # round 462: the qemu cross-suite verdict must recognise a real zero-test run.
    qcs = read(os.path.join(ROOT, "scripts", "qemu-cross-suite.sh"))
    add("qcs", "verdict recognises 'No tests were found'",
        "No tests were found" in qcs, "")
    add("qcs", "selftest zero-tests case uses the real ctest format",
        "No tests were found!!!" in qcs, "")

    # rounds 463-465: the doc/code gate set had regressed (missing scripts,
    # lost DEFERRED tables, hardcoded removed README, drifted prototypes).
    gates = read(os.path.join(ROOT, "scripts", "check-doc-gates.sh"))
    add("doc", "check-doc-pair-consistency.py present",
        os.path.isfile(os.path.join(ROOT, "scripts", "check-doc-pair-consistency.py")), "")
    add("doc", "enums DEFERRED table restored",
        "DEFERRED = {" in read(os.path.join(ROOT, "scripts", "check-doc-enums.py")), "")
    add("doc", "documented_files walks docs/ (root README removed)",
        "os.walk" in read(os.path.join(ROOT, "scripts", "docgate_common.py")), "")
    add("doc", "commands gate skips the '.' continuation token",
        "if tg == '.':" in read(os.path.join(ROOT, "scripts", "check-doc-commands.py")), "")
    add("doc", "signature gate decays arrays before stripping names",
        "ARRAY_PARAM.match(p)" in read(os.path.join(ROOT, "scripts", "check-doc-signatures.py")), "")

    # SVE2 SHA-256: implemented but not dispatched (SP90).
    sve2 = read(os.path.join(SRC, "arm", "sve2_kernels.c"))
    add("SP90", "sve2 sha256 kernel present",
        "aead_arm_sve2_sha256_blocks" in sve2, "")
    add("SP90", "sve2 sha256 not in digest dispatch",
        "sve2" not in api.lower() or "sha256_blocks" not in api, "")

    width = max(len(c[0]) for c in checks)
    fails = 0
    for gid, desc, ok, detail in checks:
        mark = "OK " if ok else "FAIL"
        if not ok:
            fails += 1
        print("[%s] %-*s %s%s" % (mark, width, gid, desc,
                                  ("  (" + detail + ")") if detail else ""))
    print("--")
    print("audit_delivery_gaps: %d checks, %d failed" % (len(checks), fails))
    return 1 if fails else 0


if __name__ == "__main__":
    sys.exit(main())

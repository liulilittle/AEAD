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
import subprocess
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


def grep_any(root, pattern):
    """Return the first (relpath, lineno, line) matching `pattern`, or None."""
    rx = re.compile(pattern)
    hits = []
    for dp, dn, fn in os.walk(root):
        for f in fn:
            if not f.endswith((".c", ".h", ".cpp", ".hpp")):
                continue
            p = os.path.join(dp, f)
            for i, line in enumerate(read(p).split("\n"), 1):
                if rx.search(line):
                    hits.append((os.path.relpath(p, root), i, line.strip()))
    return hits[0] if hits else None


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

    # round 461: the tree-coverage gate itself was reporting false gaps.  The
    # counter must read ctest's real "<n>/<m> Test: <name>" header, not the
    # `Test #<n>` shape it used to grep.  Round 579: the gate now extracts the
    # recorded names with grep -oE + sed (the counter was replaced when the
    # evidence model changed), so anchor on the extraction pattern rather than
    # on any one command form.
    gate = read(os.path.join(ROOT, "scripts", "check-tree-coverage.sh"))
    add("gate", "coverage gate counts real LastTest format",
        "grep -oE '^[0-9]+/[0-9]+ Test: " in gate
        and "grep -cE '^[0-9]+/[0-9]+ Test: '" not in gate, "")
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
        "if tg == '.' or is_placeholder(tg):"
        in read(os.path.join(ROOT, "scripts", "check-doc-commands.py")), "")
    add("doc", "signature gate decays arrays before stripping names",
        "ARRAY_PARAM.match(p)" in read(os.path.join(ROOT, "scripts", "check-doc-signatures.py")), "")

    # SVE2 SHA-256: implemented but not dispatched (SP90).
    sve2 = read(os.path.join(SRC, "arm", "sve2_kernels.c"))
    add("SP90", "sve2 sha256 kernel present",
        "aead_arm_sve2_sha256_blocks" in sve2, "")
    add("SP90", "sve2 sha256 not in digest dispatch",
        "sve2" not in api.lower() or "sha256_blocks" not in api, "")

    # Round 584: the delivery-gap report's own claims had no assertion, so it
    # could keep saying "不存在" for kernels that exist and no gate noticed.
    # Anchor the report's per-item verdicts to the code facts checked above.
    report = read(os.path.join(ROOT, "docs", "reports", "DELIVERY-GAP-AUDIT.md"))
    add("doc", "gap report agrees MD5 x4 kernel exists",
        "md5_avx2.c" in report and "| MD5 x4/x8 内核 | **不存在**" not in report, "")
    add("doc", "gap report agrees RC4 multi kernel exists",
        "rc4_multi_avx2.c" in report
        and "| RC4 多流内核 | **不存在**" not in report, "")
    add("doc", "gap report lists sanitisers as measured, not env-limited",
        "真机 ASan/TSan-MTE" not in report, "")
    # Round 585: the reports README claimed only SP*.md + 1 txt existed, and
    # declared the whole directory "not an assertion about the current tree" --
    # which contradicts the three doc checks above.  Anchor both to the disk.
    rep_dir = os.path.join(ROOT, "docs", "reports")
    md_names = sorted(n for n in os.listdir(rep_dir) if n.endswith(".md"))
    nonsp = [n for n in md_names if not n.startswith("SP") and n != "README.md"]
    readme = read(os.path.join(rep_dir, "README.md"))
    missing = [n for n in nonsp if n not in readme]
    # The count row is what makes the inventory load-bearing: without it the
    # names survive elsewhere in the prose and a deleted row goes unnoticed.
    count_row = "| 非 SP 报告 | %d" % len(nonsp)
    add("doc", "reports README lists every non-SP report",
        not missing and count_row in readme,
        "unlisted: " + ", ".join(missing) if missing else
        ("" if count_row in readme else "count row missing: " + count_row))
    add("doc", "reports README marks the gap audit as asserted",
        "活文档" in readme and "audit_delivery_gaps.py" in readme, "")
    # Round 588: plan.md still called ASan/TSan "env-limited" and listed
    # power-loss / multi-node as open G1 items, though rounds 575/582 measured
    # the sanitisers and round 583 proved those two have no subject at all.
    # The three buckets must stay separated, or the list silently regrows.
    plan = read(os.path.join(ROOT, ".opencode", "plan.md"))
    # Scope to the live block: the round-by-round entries are historical
    # records and must not be rewritten, so only this block is an assertion
    # about the present.
    b0 = plan.find("**诚实边界（长期")
    b1 = plan.find("\n### ", b0) if b0 >= 0 else -1
    longterm = plan[b0:b1] if b0 >= 0 and b1 > b0 else ""
    bucket_real = "真受限（需真硬件/真工具链）" in longterm
    bucket_na = "结构性不适用（库内零对应原语，非" in longterm
    bucket_done = "已实测通过，不再是环境限制" in longterm
    add("doc", "plan.md splits env limits into real / not-applicable / done",
        bucket_real and bucket_na and bucket_done,
        "" if (bucket_real and bucket_na and bucket_done)
        else "longterm block=%d chars, missing bucket header(s)" % len(longterm))
    add("doc", "plan.md long-term block omits measured sanitisers",
        bool(longterm) and "真机 ASan" not in longterm
        and "真机 TSan" not in longterm, "")
    # The durability / consensus primitives really are absent; if that ever
    # changes the "not applicable" bucket becomes a false claim.
    add("doc", "no persistence or consensus primitive in shipped code",
        not grep_any(os.path.join(ROOT, "src"), r"\b(fsync|O_DIRECT|fwrite)\b")
        and not grep_any(os.path.join(ROOT, "src"), r"\b(quorum|consensus)\b"),
        "")
    # Round 589: two trees carry a CMakeCache but register zero tests because
    # AEAD_BUILD_TESTS=OFF.  They are build artifacts, not untested test trees,
    # so the coverage gate rightly skips them -- but nothing recorded that
    # judgement.  Anchor it: a tests-OFF tree must register nothing, and a
    # tests-ON tree must register something.  Without this, flipping the flag
    # (tests silently not configured) would look exactly like a passing tree.
    bad_flags = []
    for name in ("install-consume", "wsl-release-native-shipped"):
        d = os.path.join(ROOT, "build", name)
        cache = read(os.path.join(d, "CMakeCache.txt"))
        if not cache:
            continue
        off = "AEAD_BUILD_TESTS:BOOL=OFF" in cache
        reg = 0
        for dp, dn, fn in os.walk(d):
            if "CTestTestfile.cmake" in fn:
                reg += len(re.findall(
                    r"add_test\(\s*[\w.-]+\s+\"",
                    read(os.path.join(dp, "CTestTestfile.cmake"))))
        if not off or reg != 0:
            bad_flags.append("%s off=%s reg=%d" % (name, off, reg))
    # Round 590: a public header that cannot be compiled on its own breaks every
    # consumer that includes it first.  Compiling all of them in isolation was a
    # dimension no gate covered: the tree always includes aead.h first, so a
    # missing transitive include stays invisible.  This is a real compile probe,
    # not a text check.
    hdr_dir = os.path.join(ROOT, "include", "aead")
    hdrs = sorted(f for f in os.listdir(hdr_dir) if f.endswith(".h"))
    broken = []
    for h in hdrs:
        src = "#include <aead/%s>\nint main(void){return 0;}\n" % h
        r = subprocess.run(
            ["gcc", "-std=c99", "-Wall", "-Wextra", "-Werror",
             "-I" + os.path.join(ROOT, "include"), "-x", "c", "-c", "-o",
             os.devnull, "-"],
            input=src, capture_output=True, text=True)
        if r.returncode != 0:
            broken.append(h)
    # Round 591: the same contract for the C++ surface.  tests/cxx pins
    # CXX_STANDARD 11 (the library minimum), but nothing proved each .hpp can
    # be included on its own or that the header survives -fno-exceptions /
    # -fno-rtti, which the wrapper advertises support for.
    hpp = sorted(f for f in os.listdir(hdr_dir) if f.endswith(".hpp"))
    inc = "-I" + os.path.join(ROOT, "include")
    hpp_broken = []
    for h in hpp:
        src = "#include <aead/%s>\nint main(){return 0;}\n" % h
        r = subprocess.run(
            ["g++", "-std=c++11", "-Wall", "-Wextra", "-Werror", inc,
             "-x", "c++", "-c", "-o", os.devnull, "-"],
            input=src, capture_output=True, text=True)
        if r.returncode != 0:
            hpp_broken.append(h)
    add("doc", "every C++ header compiles standalone at C++11",
        not hpp_broken and len(hpp) > 0,
        "broken: " + ", ".join(hpp_broken) if hpp_broken else "%d headers" % len(hpp))

    top = os.path.join(hdr_dir, "aead.hpp")
    combo_broken = []
    for flags in ([], ["-fno-exceptions"], ["-fno-rtti"],
                  ["-fno-exceptions", "-fno-rtti"]):
        if not os.path.isfile(top):
            combo_broken.append("aead.hpp missing")
            break
        src = "#include <aead/aead.hpp>\nint main(){return 0;}\n"
        r = subprocess.run(
            ["g++", "-std=c++11", "-Wall", "-Wextra", "-Werror"] + flags
            + [inc, "-x", "c++", "-c", "-o", os.devnull, "-"],
            input=src, capture_output=True, text=True)
        if r.returncode != 0:
            combo_broken.append(" ".join(flags) or "default")
    add("doc", "aead.hpp builds with -fno-exceptions / -fno-rtti",
        not combo_broken, "broken combos: " + ", ".join(combo_broken))

    # Round 592: comments that name a file must name one that exists.  C11
    # forbids describing mechanisms that are not there, and a dangling doc
    # pointer sends the reader to a file that was never written.
    #
    # Scope: comment lines only, backticked or bare.  Three classes are exempt
    # because their path is not a path into this tree:
    #   - .opencode/tmp/ scratch generators, deleted once their output lands;
    #   - build artifacts, resolved against a build directory not the root;
    #   - third-party sources, identified by an attribution word on the same
    #     line or the one above (the sentence that introduces the citation).
    DOCREF = re.compile(r"`(\.?/?(?:docs|scripts|tests|include|src|cmake|"
                        r"\.opencode)/[\w./-]+\.(?:md|sh|py|c|h|hpp|cmake|txt))`")
    BAREREF = re.compile(r"(?<![`\w/])(\.?/?(?:docs|scripts|tests|include|src|cmake|"
                         r"\.opencode)/[\w./-]+\.(?:md|sh|py|c|h|hpp|cmake|txt))(?![`\w])")
    C_COMMENT = re.compile(r"^\s*(?:/\*|\*|//)")
    SH_COMMENT = re.compile(r"^\s*#")
    TRANSIENT = ".opencode/tmp/"
    ARTIFACTS = ("CTestTestfile.cmake",)
    ATTRIBUTION = ("John the Ripper", "reference's", "third-party",
                   "upstream", "NIST", "OpenSSL")

    def normalise(ref):
        for prefix in ("./", "/"):
            if ref.startswith(prefix):
                ref = ref[len(prefix):]
        return ref

    def exempt(ref, prev, line):
        if normalise(ref).startswith(TRANSIENT):
            return True
        if os.path.basename(ref) in ARTIFACTS:
            return True
        context = prev + " " + line
        return any(marker in context for marker in ATTRIBUTION)

    dangling = []
    scanned = 0
    for sub in ("tests", "scripts", "src", "include"):
        for dp, dn, fn in os.walk(os.path.join(ROOT, sub)):
            for f in fn:
                ext = os.path.splitext(f)[1]
                if ext not in (".c", ".h", ".cpp", ".hpp", ".sh", ".py"):
                    continue
                p = os.path.join(dp, f)
                scanned += 1
                text = read(p)
                if "\n" not in text and not text:
                    continue
                marker = C_COMMENT if ext in (".c", ".h", ".cpp", ".hpp") else SH_COMMENT
                lines = text.split("\n")
                for i, line in enumerate(lines):
                    if not marker.match(line):
                        continue
                    refs = set(DOCREF.findall(line)) | set(BAREREF.findall(line))
                    for ref in refs:
                        if exempt(ref, lines[i - 1] if i else "", line):
                            continue
                        if not os.path.exists(os.path.join(ROOT, normalise(ref))):
                            dangling.append("%s -> %s" % (
                                os.path.relpath(p, ROOT).replace("\\", "/"), ref))
    add("doc", "file paths cited in comments exist",
        not dangling and scanned > 0,
        ("dangling(%d): " % len(dangling)) + "; ".join(sorted(set(dangling))[:4])
        if dangling else "%d files scanned" % scanned)

    add("doc", "every public header compiles standalone",
        not broken and len(hdrs) > 0,
        "broken: " + ", ".join(broken) if broken else "%d headers" % len(hdrs))

    add("doc", "tests-OFF build trees register no tests",
        not bad_flags, "; ".join(bad_flags))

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

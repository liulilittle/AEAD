#!/usr/bin/env python3
# Platform-table gate: a test count printed in docs/PORTABILITY.md must match a
# number CTest can reproduce from this tree.
#
# Round 788 found the whole table stale by 5 to 11 tests per row: x86-64 claimed
# 82/82 while ctest reports 90, RISC-V claimed 72/72 while it reports 70, and
# s390x claimed "59-test gate" while scripts/build-s390x-endian.sh runs 61 with
# 8 skips. Nothing caught this because no gate ever compared a published count
# against the tree; the numbers had been copied forward since the commit that
# introduced the table.
#
# What is checked, and what is not:
#
#   Checked: the x86-64 rows, because `ctest -N` on this host is authoritative
#   for them. Each "N/N" in the x86-64 rows must equal that count.
#
#   Not checked: the "N/N" counts in the cross rows (AArch64, ARMv7, RISC-V,
#   i686, MIPS64).  They depend on the toolchain of the machine that ran them,
#   and the doc records one such run. Reproducing them needs the emulator plus
#   the matching build tree, which a gate cannot assume.
#
#   Checked: the s390x row's skip count, because it does not depend on a run.
#   The row states "61 pass + 8 skip", and which tests are skipped is decided by
#   tests/qemu-s390x.expect, a file in this tree. Round 799 compared every cross
#   row by hand against the configured build trees and found the arithmetic
#   consistent: each row's pass count equals that tree's registered total minus
#   the tests the target excludes, which is one for the cross targets and two for
#   s390x. Only the s390x half is checkable without the emulator.
#
# A row whose count is deliberately omitted (MSVC, whose suite cannot run on
# Linux) is allowed: the absence of a number is honest, a wrong number is not.
import io
import os
import re
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
DOC = os.path.join(ROOT, 'docs/PORTABILITY.md')

COUNT = re.compile(r'\b(\d+)\s*/\s*(\d+)\b')
# Rows whose count this gate can verify on the host it runs on.
LOCAL = re.compile(r'^\|\s*x86-64 Linux\s*\|')


def ctest_count():
    """Test count CTest reports for a configured build tree, or None."""
    for cand in ('build/wsl-release-native', 'build', 'build/tests'):
        path = os.path.join(ROOT, cand)
        if not os.path.isfile(os.path.join(path, 'CTestTestfile.cmake')):
            continue
        try:
            out = subprocess.run(['ctest', '-N'], cwd=path,
                                 capture_output=True, text=True).stdout
        except OSError:
            continue
        m = re.search(r'Total Tests:\s*(\d+)', out)
        if m:
            return int(m.group(1))
    return None


def main():
    if not os.path.isfile(DOC):
        print('RESULT: FAIL -- %s is missing; the scan is not working' % DOC)
        return 1
    actual = ctest_count()
    if actual is None:
        print('RESULT: FAIL -- no configured build tree; cannot verify any '
              'published test count')
        return 1

    rows = 0
    claims = 0
    fails = []
    in_table = False
    for lineno, raw in enumerate(
            io.open(DOC, encoding='utf-8', errors='replace'), 1):
        line = raw.rstrip('\n')
        if line.startswith('| Platform'):
            in_table = True
            continue
        if in_table and not line.startswith('|'):
            in_table = False
        if not in_table or not LOCAL.match(line):
            continue
        rows += 1
        m = COUNT.search(line)
        if not m:
            continue
        claims += 1
        passed, total = int(m.group(1)), int(m.group(2))
        if passed != total:
            fails.append('%s:%d: claims %d/%d, a suite where some tests did '
                         'not pass; this tree has %d tests and all pass'
                         % ('docs/PORTABILITY.md', lineno, passed, total,
                            actual))
        elif total != actual:
            fails.append('%s:%d: claims %d tests, ctest reports %d'
                         % ('docs/PORTABILITY.md', lineno, total, actual))

    if rows == 0:
        print('RESULT: FAIL -- no x86-64 rows found in the platform table; the '
              'parser is not working')
        return 1
    if claims == 0:
        print('RESULT: FAIL -- no test count found in the x86-64 rows; the '
              'parser is not working')
        return 1

    # The s390x row states an outcome pair, "61 pass + 8 skip", which is a
    # different claim from the "N/N" rows: N/N is a run count the host here
    # cannot reproduce, but the number of skipped tests *is* checkable.  It must
    # equal the SKIP entries in the s390x expectation manifest, which is the file
    # that decides them.  Round 799 checked every cross row by hand and found the
    # arithmetic already consistent, so this guard exists to keep it that way.
    if not os.path.isfile(EXPECT):
        print('RESULT: FAIL -- %s is missing; the documented skip count cannot '
              'be verified' % os.path.relpath(EXPECT, ROOT))
        return 1
    skip_claims, skip_fails = check_s390x_skips()
    fails.extend(skip_fails)
    if skip_claims == 'row':
        print('RESULT: FAIL -- the s390x row no longer states "N pass + M '
              'skip"; the parser is not working')
        return 1

    if fails:
        print('=== platform-table gate: %d problem(s) ===' % len(fails))
        for f in fails:
            print('  FAIL', f)
        return 1
    print('RESULT: PASS -- %d local row(s) state the %d tests ctest reports; '
          'the s390x pass and skip counts match the tree' % (claims, actual))
    return 0


S390X_ROW = re.compile(r'^\|\s*s390x[^|]*\|[^|]*\|[^|]*\|\s*[^|]*?'
                       r'(\d+)\s+pass\s*\+\s*(\d+)\s+skip')
EXPECT = os.path.join(ROOT, 'tests/qemu-s390x.expect')
EXPECT_ENTRY = re.compile(
    r'^\s*(test_[a-z0-9_]+)\s+s390x\s+(PASS|PARTIAL|SKIP)', re.M)
# The directories build-s390x-endian.sh globs for tests, and the sources it
# refuses to compile because they need the target's libcrypto.
S390X_GROUPS = ('tests/smoke', 'tests/selftest', 'tests/soft', 'tests/pq',
                'tests/modes', 'tests/aead', 'tests/api', 'tests/digest')
S390X_UNBUILDABLE = {'test_aead_diff.c', 'test_digest_openssl.c',
                     'test_digest_sm3_openssl.c',
                     'test_digest_sm3_batch_openssl.c'}


def s390x_run_count():
    """How many tests the s390x gate selects, derived from the tree.

    The script globs eight directories, drops four sources it cannot link, then
    drops any test the manifest marks SKIP.  What remains is the run set, and
    every one of them is counted as passed: a failure aborts the gate.
    """
    manifest = {}
    for m in EXPECT_ENTRY.finditer(
            io.open(EXPECT, encoding='utf-8', errors='replace').read()):
        manifest[m.group(1)] = m.group(2)
    picked = set()
    for group in S390X_GROUPS:
        base = os.path.join(ROOT, group)
        if not os.path.isdir(base):
            return None, manifest
        for name in os.listdir(base):
            if name.startswith('test_') and name.endswith('.c') \
                    and name not in S390X_UNBUILDABLE:
                picked.add(name[:-2])
    return len([p for p in picked if manifest.get(p) != 'SKIP']), manifest


def check_s390x_skips():
    """Compare the row's "N pass + M skip" against the tree and the manifest.

    Returns (status, fails).  status is 'ok' when the row stated the pair,
    'row' when it no longer does (the caller reports a parser failure), and
    'tree' when the trees needed to derive the numbers are missing (the failure
    text says which).
    """
    manifest = {}
    for m in EXPECT_ENTRY.finditer(
            io.open(EXPECT, encoding='utf-8', errors='replace').read()):
        manifest[m.group(1)] = m.group(2)
    skipped = len([n for n, o in manifest.items() if o == 'SKIP'])
    runs, _ = s390x_run_count()
    if runs is None:
        return 'tree', ['one of the s390x test directories is missing; the '
                        'pass count cannot be derived']
    claimed_pass = claimed_skip = None
    lineno_seen = 0
    for lineno, raw in enumerate(
            io.open(DOC, encoding='utf-8', errors='replace'), 1):
        m = S390X_ROW.match(raw.rstrip('\n'))
        if m:
            claimed_pass = int(m.group(1))
            claimed_skip = int(m.group(2))
            lineno_seen = lineno
            break
    if claimed_pass is None:
        return 'row', []
    fails = []
    if claimed_pass != runs:
        fails.append('%s:%d: claims %d passing tests, the gate selects %d '
                     '(eight globbed directories, minus four unbuildable '
                     'sources, minus the SKIP entries in scope)'
                     % ('docs/PORTABILITY.md', lineno_seen, claimed_pass, runs))
    if claimed_skip != skipped:
        fails.append('%s:%d: claims %d skipped tests, %s lists %d SKIP entries'
                     % ('docs/PORTABILITY.md', lineno_seen, claimed_skip,
                        os.path.relpath(EXPECT, ROOT), skipped))
    return 'ok', fails


if __name__ == '__main__':
    sys.exit(main())

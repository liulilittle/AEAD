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
#   Not checked: the cross rows (AArch64, ARMv7, RISC-V, i686, MIPS64, s390x).
#   Their counts depend on the toolchain of the machine that ran them, and the
#   doc records one such run. Reproducing them needs the emulator plus the
#   matching build tree, which a gate cannot assume. They are documented as
#   measured with a stated exclusion instead, so a reader can re-run the same
#   command.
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

    if fails:
        print('=== platform-table gate: %d problem(s) ===' % len(fails))
        for f in fails:
            print('  FAIL', f)
        return 1
    print('RESULT: PASS -- %d local row(s) state the %d tests ctest reports'
          % (claims, actual))
    return 0


if __name__ == '__main__':
    sys.exit(main())

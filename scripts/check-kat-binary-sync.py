#!/usr/bin/env python3
"""Gate: tests/oracle/verify_kats matches its source and its vector headers.

Two independent bindings are checked, because either one alone can be fooled:

  1. **Binary vs source.** `verify_kats` is a committed build product. Round
     808 found it 243 rows stale: commit c89a91b added check_camellia() to
     verify_kats.c but never rebuilt the binary, so the shipped executable
     ran 174 rows while the source compiles to 417.  Rebuilding from the
     current source and comparing the reported row totals catches that.

  2. **Rows reported vs rows declared.** verify_kats prints
     "ROWS <checked> checked, <skipped> skipped, <total> total".  The total
     must equal the number of record initialisers across tests/vectors/kat_*.h,
     which is counted here from the headers directly.

Both halves fail closed: a build failure, a missing binary or a run that
prints no ROWS line all report "the scan is not working" rather than pass.
"""
import glob
import io
import os
import re
import subprocess
import sys
import tempfile

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ORACLE_DIR = os.path.join(ROOT, 'tests', 'oracle')
SRC = os.path.join(ORACLE_DIR, 'verify_kats.c')
BIN = os.path.join(ORACLE_DIR, 'verify_kats')
VECTORS = os.path.join(ROOT, 'tests', 'vectors')

ROWS = re.compile(r'ROWS\s+(\d+)\s+checked,\s*(\d+)\s+skipped,\s*(\d+)\s+total')


def declared_rows():
    """Record initialisers across the KAT headers, counted from the files."""
    total = 0
    for path in sorted(glob.glob(os.path.join(VECTORS, 'kat_*.h'))):
        text = io.open(path, encoding='utf-8', errors='replace').read()
        total += len(re.findall(r'^\s*\{', text, re.M))
    return total


def run(binary):
    """(checked, skipped, total) from a verify_kats run, or None."""
    try:
        out = subprocess.run([binary], capture_output=True, text=True,
                             timeout=300)
    except (OSError, subprocess.SubprocessError):
        return None
    m = ROWS.search(out.stdout)
    if not m:
        return None
    return tuple(int(g) for g in m.groups()), out.returncode


def build(workdir):
    """Compile the current source into workdir; return the path or None."""
    out_bin = os.path.join(workdir, 'verify_kats')
    try:
        r = subprocess.run(
            ['gcc', '-std=c99', '-O2', '-Wall', '-Wextra', '-Werror',
             '-I' + VECTORS, '-o', out_bin, SRC, '-lcrypto'],
            capture_output=True, text=True, timeout=300)
    except (OSError, subprocess.SubprocessError):
        return None
    if r.returncode != 0:
        print('  build stderr: %s' % r.stderr.strip().splitlines()[-1:])
        return None
    return out_bin


def main():
    if not os.path.isfile(SRC):
        print('RESULT: FAIL -- %s is missing; the scan is not working' % SRC)
        return 1
    if not os.path.isfile(BIN):
        print('RESULT: FAIL -- %s is missing; the scan is not working' % BIN)
        return 1

    declared = declared_rows()
    if declared == 0:
        print('RESULT: FAIL -- no record initialisers found under %s; the '
              'scan is not working' % VECTORS)
        return 1

    shipped = run(BIN)
    if shipped is None:
        print('RESULT: FAIL -- %s printed no ROWS line; the scan is not working'
              % os.path.relpath(BIN, ROOT))
        return 1
    (s_checked, s_skipped, s_total), s_rc = shipped

    with tempfile.TemporaryDirectory() as td:
        fresh_bin = build(td)
        if fresh_bin is None:
            print('RESULT: FAIL -- could not rebuild verify_kats from source; '
                  'the scan is not working')
            return 1
        fresh = run(fresh_bin)
        if fresh is None:
            print('RESULT: FAIL -- the rebuilt verify_kats printed no ROWS '
                  'line; the scan is not working')
            return 1
        (f_checked, f_skipped, f_total), f_rc = fresh

    if s_total != f_total:
        print('RESULT: FAIL -- the committed binary reports %d row(s) but the '
              'current source compiles to %d: rebuild tests/oracle/verify_kats'
              % (s_total, f_total))
        return 1
    if f_total != declared:
        print('RESULT: FAIL -- the source reports %d row(s) but the KAT headers '
              'declare %d' % (f_total, declared))
        return 1
    if s_rc != 0 or f_rc != 0:
        print('RESULT: FAIL -- verify_kats exited %d (committed) / %d (rebuilt)'
              % (s_rc, f_rc))
        return 1
    # Re-assert the shipped binary's own total.  Without this, deleting the
    # comparison above would leave the final message passing on the rebuilt
    # numbers while the committed binary still covered the old set -- measured
    # in the round-808 mutation: a 179-row binary then reported PASS next to
    # "422 declared".
    if s_total != declared:
        print('RESULT: FAIL -- the committed binary reports %d row(s), below '
              'the %d the KAT headers declare' % (s_total, declared))
        return 1

    print('RESULT: PASS -- verify_kats binary and source both cover %d row(s) '
          '(%d checked, %d skipped), matching %d declared in the KAT headers'
          % (s_total, s_checked, s_skipped, declared))
    return 0

if __name__ == '__main__':
    sys.exit(main())

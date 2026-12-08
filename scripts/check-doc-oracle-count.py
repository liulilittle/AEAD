#!/usr/bin/env python3
"""Gate: the baseline corpus size stated in VERIFICATION_ORACLE.md is real.

The page shows a transcript of `scripts/gen-vectors.sh --count 2000` whose
last line is "algorithms: 46, cases: 92000, seed: 12345", then states
"46 algorithms x 2000 cases = 92000 baseline entries".  Those numbers are
checkable against two independent artefacts that ship with the tree:

  * `tests/oracle/ossl_oracle --list` -- the authority the generator itself
    uses (`ALGOS=$("$ORACLE" --list)`), so a mismatch means the page or the
    corpus is stale;
  * the number of files under `tests/vectors/generated/`.

Checking both matters: the `--list` count could change while a stale
generated/ still holds the old files, and the page would then agree with
neither the code nor the shipped data.

Half-scans fail: an unreadable oracle, an empty generated/ directory, or a
page whose claim cannot be parsed all exit 1 rather than pass.
"""
import io
import os
import re
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
PAGE = os.path.join(ROOT, 'tests', 'vectors', 'VERIFICATION_ORACLE.md')
ORACLE = os.path.join(ROOT, 'tests', 'oracle', 'ossl_oracle')
GENERATED = os.path.join(ROOT, 'tests', 'vectors', 'generated')

EN_CLAIM = re.compile(
    r'(\d+)\s+algorithms?\s+x\s+(\d+)\s+cases?\s*=\s*(\d+)\s+baseline', re.I)
ZH_CLAIM = re.compile(u'(\\d+)\\s*个算法\\s*[x×]\\s*(\\d+)\\s*条\\s*=\\s*(\\d+)\\s*条基线')


def oracle_algorithms():
    """The algorithm list the generator uses, or None if unavailable."""
    if not os.access(ORACLE, os.X_OK):
        return None
    try:
        out = subprocess.run([ORACLE, '--list'], capture_output=True,
                             text=True, timeout=120)
    except (OSError, subprocess.SubprocessError):
        return None
    if out.returncode != 0:
        return None
    names = [l.strip() for l in out.stdout.splitlines() if l.strip()]
    return names or None


def generated_count():
    if not os.path.isdir(GENERATED):
        return None
    names = [n for n in os.listdir(GENERATED) if n.endswith('.txt')]
    return len(names) or None


def main():
    if not os.path.isfile(PAGE):
        print('RESULT: FAIL -- %s is missing; the scan is not working' % PAGE)
        return 1
    text = io.open(PAGE, encoding='utf-8', errors='replace').read()

    claim = EN_CLAIM.search(text) or ZH_CLAIM.search(text)
    if not claim:
        print('RESULT: FAIL -- VERIFICATION_ORACLE.md no longer states '
              '"N algorithms x M cases = T baseline"; the parser is not working')
        return 1
    n_algos = int(claim.group(1))
    n_cases = int(claim.group(2))
    n_total = int(claim.group(3))

    algos = oracle_algorithms()
    if algos is None:
        print('RESULT: FAIL -- cannot read the algorithm list from '
              'tests/oracle/ossl_oracle --list; the scan is not working')
        return 1
    files = generated_count()
    if files is None:
        print('RESULT: FAIL -- %s holds no .txt baseline; the scan is not working'
              % GENERATED)
        return 1

    if n_algos != len(algos):
        print('RESULT: FAIL -- the page says %d algorithm(s), ossl_oracle --list '
              'reports %d' % (n_algos, len(algos)))
        return 1
    if n_algos != files:
        print('RESULT: FAIL -- the page says %d algorithm(s), %s holds %d '
              'baseline file(s)' % (n_algos, os.path.relpath(GENERATED, ROOT),
                                    files))
        return 1
    if n_algos * n_cases != n_total:
        print('RESULT: FAIL -- the page says %d x %d = %d, which is not the '
              'arithmetic product' % (n_algos, n_cases, n_total))
        return 1

    print('RESULT: PASS -- %d algorithm(s) x %d case(s) = %d, matching '
          'ossl_oracle --list and %d baseline file(s)'
          % (n_algos, n_cases, n_total, files))
    return 0


if __name__ == '__main__':
    sys.exit(main())

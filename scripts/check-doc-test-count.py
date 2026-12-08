#!/usr/bin/env python3
"""Gate: the test count stated in docs/build.md matches a configured tree.

The page tells a reader to run `ctest --test-dir build/wsl-release-native` and
then says how many tests that produces.  Round 805 found it claiming 37 while
the tree registered 90 -- the table had stopped growing with the suite, and a
reader had no way to notice.

Only the number is checked here, not the table's contents: the table is a
reading aid and may name groups selectively, but the sentence that states a
count is a factual claim about the tree the page itself names.

Scope guard: if no configured tree can be found, or the page's sentence cannot
be parsed, exit 1 rather than pass -- a scan that read nothing must not look
like a scan that found nothing wrong.
"""
import io
import os
import re
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
PAGE = os.path.join(ROOT, 'docs', 'build.md')

CLAIM = re.compile(r'(\d+)\s+tests? in the default configuration')
TREE_HINT = re.compile(r'ctest\s+--test-dir\s+(\S+)')


def registered_count(tree):
    """Number of tests CTest registers in `tree`, or None if unreadable."""
    if not os.path.isdir(tree):
        return None
    try:
        out = subprocess.run(
            ['ctest', '-N', '--test-dir', tree],
            capture_output=True, text=True, timeout=120).stdout
    except (OSError, subprocess.SubprocessError):
        return None
    m = re.search(r'Total Tests:\s*(\d+)', out)
    return int(m.group(1)) if m else None


def main():
    if not os.path.isfile(PAGE):
        print('RESULT: FAIL -- %s is missing; the scan is not working' % PAGE)
        return 1
    text = io.open(PAGE, encoding='utf-8', errors='replace').read()

    claim = CLAIM.search(text)
    if not claim:
        print('RESULT: FAIL -- docs/build.md no longer states a test count; '
              'the parser is not working')
        return 1
    claimed = int(claim.group(1))

    # The page names its tree in the same fenced command block; prefer that,
    # then fall back to the conventional native tree.
    trees = []
    for rel in TREE_HINT.findall(text):
        p = rel if os.path.isabs(rel) else os.path.join(ROOT, rel)
        if p not in trees:
            trees.append(p)
    fallback = os.path.join(ROOT, 'build', 'wsl-release-native')
    if fallback not in trees:
        trees.append(fallback)

    for tree in trees:
        actual = registered_count(tree)
        if actual is None:
            continue
        if actual != claimed:
            print('RESULT: FAIL -- docs/build.md says %d test(s) in the default '
                  'configuration, but %s registers %d'
                  % (claimed, os.path.relpath(tree, ROOT), actual))
            return 1
        print('RESULT: PASS -- docs/build.md states %d test(s) and %s registers %d'
              % (claimed, os.path.relpath(tree, ROOT), actual))
        return 0

    print('RESULT: FAIL -- no configured build tree was found to check the '
          'documented test count against; the scan is not working')
    return 1


if __name__ == '__main__':
    sys.exit(main())

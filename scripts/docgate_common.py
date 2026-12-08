#!/usr/bin/env python3
"""Shared helpers for the documentation/code consistency gates.

SP303: `documented_files()` was duplicated verbatim in check-doc-args.py,
check-doc-commands.py and check-doc-values.py.  A scan root added to one copy
would be silently absent from the others (the exact blind spot SP298 found in
check-doc-values.py).  Keeping one definition here makes the scan scope a
single fact.
"""
import os
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))

# A narrowed scan scope fails silently: the gates simply check fewer files and
# still print PASS (measured: flattening this function to os.listdir dropped
# check-doc-args from 31 to 8 arguments and check-doc-values from 6 to 1, with
# rc=0 in both cases).  Every real docs tree has subdirectories, so requiring
# at least one nested file turns "the walk stopped descending" into a failure
# instead of a smaller number nobody reads.
MIN_NESTED = 1


def documented_files():
    """README.md plus every .md under docs/, recursively."""
    out = []
    d = os.path.join(ROOT, 'docs')
    for dirpath, dirnames, filenames in os.walk(d):
        dirnames[:] = [x for x in dirnames if x not in ('CMakeFiles',)]
        for f in sorted(filenames):
            if f.endswith('.md'):
                out.append(os.path.join(dirpath, f))
    nested = [p for p in out if os.path.dirname(p) != d]
    if len(nested) < MIN_NESTED:
        message = ('scan scope is not recursive -- %d file(s) found, only %d '
                   'of them below %s (need >= %d)'
                   % (len(out), len(nested), d, MIN_NESTED))
        # sys.exit(str) writes to stderr only, which left the three consumers
        # with no stdout at all on failure (measured: rc=1, stdout empty), so
        # their failure looked exactly like a crash.
        print('RESULT: FAIL -- docgate_common: %s' % message)
        sys.exit(1)
    return out

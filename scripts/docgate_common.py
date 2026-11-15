#!/usr/bin/env python3
"""Shared helpers for the documentation/code consistency gates.

SP303: `documented_files()` was duplicated verbatim in check-doc-args.py,
check-doc-commands.py and check-doc-values.py.  A scan root added to one copy
would be silently absent from the others (the exact blind spot SP298 found in
check-doc-values.py).  Keeping one definition here makes the scan scope a
single fact.
"""
import os

ROOT = '/mnt/f/AEAD'


def documented_files():
    """README.md plus every .md under docs/, recursively."""
    # The top-level README was split into docs/README.en.md and
    # docs/README.zh.md (round 463: the four gates crashed with
    # FileNotFoundError on the removed root file).  docs/ is walked
    # recursively below, so both files are covered by the same scan.
    out = []
    d = os.path.join(ROOT, 'docs')
    for dirpath, dirnames, filenames in os.walk(d):
        dirnames[:] = [x for x in dirnames if x not in ('CMakeFiles',)]
        for f in sorted(filenames):
            if f.endswith('.md'):
                out.append(os.path.join(dirpath, f))
    return out

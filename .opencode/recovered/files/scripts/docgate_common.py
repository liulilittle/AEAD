#!/usr/bin/env python3
"""Shared helpers for the documentation/code consistency gates.

SP303: `documented_files()` was duplicated verbatim in check-doc-args.py,
check-doc-commands.py and check-doc-values.py.  A scan root added to one copy
would be silently absent from the others (the exact blind spot SP298 found in
check-doc-values.py).  Keeping one definition here makes the scan scope a
single fact.
"""
import os
import re

ROOT = '/mnt/f/AEAD'


def documented_files():
    """README.md plus every .md under docs/, recursively."""
    out = [os.path.join(ROOT, 'README.md')]
    d = os.path.join(ROOT, 'docs')
    for dirpath, dirnames, filenames in os.walk(d):
        dirnames[:] = [x for x in dirnames if x not in ('CMakeFiles',)]
        for f in sorted(filenames):
            if f.endswith('.md'):
                out.append(os.path.join(dirpath, f))
    return out


def blocks(t):
    """Yield the body of every fenced code block in a markdown document.

    Both ```` ``` ```` and `~~~` fences are accepted, and the closing fence
    must match the opening one.  An info string (```` ```c ````) is allowed.
    """
    lines = t.split('\n')
    i = 0
    while i < len(lines):
        m = re.match(r'^\s*(```|~~~)\s*(\S*)\s*$', lines[i])
        if m:
            fence = m.group(1)
            body = []
            i += 1
            while i < len(lines) and not re.match(r'^\s*' + re.escape(fence) + r'\s*$', lines[i]):
                body.append(lines[i])
                i += 1
            yield '\n'.join(body)
        i += 1

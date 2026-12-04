#!/usr/bin/env python3
# Public-identifier gate: every AEAD_* name written in a docs/api page must be
# reachable from include/aead.
#
# Round 785 found `AEAD_AD_FLAT_MAX` in aead_aead.{en,zh}.md. That macro is
# defined at src/aead/aead_policy.c:548, inside a .c file, so a reader who
# follows the docs and writes `#include <aead/aead.h>` cannot name it: the
# page promises a constant the public headers never declare. The same text is
# also where the 1024-byte limit lives, so the page has to state the number
# directly instead of pointing at a private symbol.
#
# Scope is docs/api on purpose. Other tracked pages legitimately name build
# options (docs/build.md: AEAD_BUILD_TESTS, AEAD_ARCH_*), test-harness macros
# (tests/harness/README.md: AEAD_CHECK*, AEAD_TEST*), environment variables,
# vector names and internal contract notes (src/**/CONTRACT_NOTES.md). None of
# those claim to be part of the public API.
#
# A trailing underscore is a wildcard in this corpus, not a name: the
# handshake page writes `AEAD_TLS_HS_STATE_*` and also `AEAD_TLS_HS_STATE_`,
# both meaning "every state value". A name ending in `_` must therefore still
# match a real family in the headers, with at least one member.
import io
import os
import re
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
DOCS_API = os.path.join(ROOT, 'docs/api')
INC = os.path.join(ROOT, 'include/aead')

TOKEN = re.compile(r'\bAEAD_[A-Z0-9]+[A-Z0-9_]*(?:\*)?')
SIMPLE = re.compile(r'^AEAD_[A-Z0-9_]+$')


def public_names():
    """Every identifier a caller can name after including the public headers."""
    names = set()
    if not os.path.isdir(INC):
        return names
    for f in sorted(os.listdir(INC)):
        if not f.endswith(('.h', '.hpp')):
            continue
        txt = io.open(os.path.join(INC, f), encoding='utf-8',
                      errors='replace').read()
        for m in re.finditer(r'^\s*#\s*define\s+([A-Za-z_][A-Za-z0-9_]*)',
                             txt, re.M):
            names.add(m.group(1))
        for m in re.finditer(r'\b[A-Za-z_][A-Za-z0-9_]*\b', txt):
            names.add(m.group(0))
    return names


def doc_pages():
    if not os.path.isdir(DOCS_API):
        return []
    return [os.path.join(DOCS_API, f) for f in sorted(os.listdir(DOCS_API))
            if f.endswith('.md')]


def prose_tokens(path):
    """Yield (lineno, token) for AEAD_* names outside fenced code."""
    in_fence = False
    with io.open(path, encoding='utf-8', errors='replace') as fh:
        for lineno, raw in enumerate(fh, 1):
            if raw.lstrip().startswith('```'):
                in_fence = not in_fence
                continue
            if in_fence:
                continue
            for m in TOKEN.finditer(raw):
                yield lineno, m.group(0)


def expands(name, names):
    """A trailing underscore or star means "some member of this family"."""
    if SIMPLE.match(name) and not name.endswith('_'):
        return name in names
    prefix = name.rstrip('*')
    return any(n.startswith(prefix) and n != prefix for n in names)


def main():
    names = public_names()
    if not names:
        print('RESULT: FAIL -- no public header names found; the scan is not '
              'working')
        return 1
    pages = doc_pages()
    if not pages:
        print('RESULT: FAIL -- no pages under docs/api; the scan is not working')
        return 1

    fails = []
    checked = 0
    for path in pages:
        rel = os.path.relpath(path, ROOT).replace('\\', '/')
        for lineno, token in prose_tokens(path):
            if token.endswith('*'):
                token = token.rstrip('*')
            if not token or token == 'AEAD_':
                continue
            checked += 1
            if not expands(token, names):
                fails.append('%s:%d: names %s, which no public header declares'
                             % (rel, lineno, token))

    if fails:
        print('=== public-identifier gate: %d problem(s) ===' % len(fails))
        for m in fails:
            print('  FAIL', m)
        return 1
    print('RESULT: PASS -- %d AEAD_* name(s) in %d docs/api pages all resolve '
          'to include/aead' % (checked, len(pages)))
    return 0


if __name__ == '__main__':
    sys.exit(main())

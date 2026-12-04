#!/usr/bin/env python3
# Public-identifier gate: every AEAD_* name written in a tracked docs/ page must
# be one a reader can reach from the build system or the public headers.
#
# Round 785 found `AEAD_AD_FLAT_MAX` in aead_aead.{en,zh}.md. That macro is
# defined at src/aead/aead_policy.c:548, inside a .c file, so a reader who
# follows the docs and writes `#include <aead/aead.h>` cannot name it: the
# page promises a constant the public headers never declare. The same text is
# also where the 1024-byte limit lives, so the page has to state the number
# directly instead of pointing at a private symbol.
#
# A name is accepted when any authoritative source declares it:
#
#   1. include/aead/*.h, *.hpp   -- the public API;
#   2. CMake `option(...)` and `set(... CACHE ...)`  -- build switches, which
#      the pages under docs/ document on purpose (docs/build.md);
#   3. `-DX` / `target_compile_definitions` in build files -- compile flags;
#   4. `getenv("X")` and `os.environ["X"]` literals -- environment variables.
#
# Rounds 785 measured what each source buys. Across the whole repository, 54
# prose sites named a symbol the public headers do not declare, spanning 28
# distinct names. With the four sources above, docs/ has zero residual and the
# remaining 25 sites sit under src/ and tests/, where the CONTRACT_NOTES are
# internal by design and the harness README documents macros that live in
# tests/harness. Those pages are out of scope: they do not claim to describe
# the public API.
#
# A trailing underscore or star is a wildcard in this corpus, not a name: the
# handshake page writes `AEAD_TLS_HS_STATE_*` and also `AEAD_TLS_HS_STATE_`,
# both meaning "every state value". Such a token must still match a real
# family, with at least one member.
import io
import os
import re
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
DOCS = os.path.join(ROOT, 'docs')
INC = os.path.join(ROOT, 'include/aead')

TOKEN = re.compile(r'\bAEAD_[A-Z0-9]+[A-Z0-9_]*(?:\*)?')
SIMPLE = re.compile(r'^AEAD_[A-Z0-9_]+$')
SKIP_DIRS = {'.git', 'build', 'reports', 'superpowers', '__pycache__',
             'node_modules'}
# The gate reads the tracked docs/ pages, not whatever is on disk.  A clean
# clone has no copy of the internal notes .gitignore names, so walking the
# worktree would check a different set of pages locally than in CI.  The
# authority is the git index; round 794 found the hand-kept exclusion list had
# drifted away from it.
BUILD_FILES = ('CMakeLists.txt',)
BUILD_SUFFIX = '.cmake'


def read(path):
    return io.open(path, encoding='utf-8', errors='replace').read()


def header_names():
    names = set()
    if not os.path.isdir(INC):
        return names
    for f in sorted(os.listdir(INC)):
        if not f.endswith(('.h', '.hpp')):
            continue
        for m in re.finditer(r'\b[A-Za-z_][A-Za-z0-9_]*\b',
                             read(os.path.join(INC, f))):
            names.add(m.group(0))
    return names


def cmake_names():
    names = set()
    texts = []
    for name in BUILD_FILES:
        p = os.path.join(ROOT, name)
        if os.path.isfile(p):
            texts.append(read(p))
    for dp, dn, fn in os.walk(ROOT):
        dn[:] = [d for d in dn if d not in SKIP_DIRS and not d.startswith('.')]
        for f in fn:
            if f.endswith(BUILD_SUFFIX):
                texts.append(read(os.path.join(dp, f)))
    for t in texts:
        for m in re.finditer(r'\boption\s*\(\s*([A-Za-z_][A-Za-z0-9_]*)', t):
            names.add(m.group(1))
        for m in re.finditer(r'\bset\s*\(\s*([A-Za-z_][A-Za-z0-9_]*)'
                             r'[^)]*CACHE', t, re.S):
            names.add(m.group(1))
        for m in re.finditer(r'-D\s*(AEAD_[A-Z0-9_]+)', t):
            names.add(m.group(1))
        for m in re.finditer(r'target_compile_definitions?\s*\('
                             r'[^)]*?(AEAD_[A-Z0-9_]+)', t, re.S):
            names.add(m.group(1))
    return names


def env_names():
    names = set()
    for sub in ('src', 'tests', 'include', 'bench', 'scripts'):
        base = os.path.join(ROOT, sub)
        if not os.path.isdir(base):
            continue
        for dp, dn, fn in os.walk(base):
            for f in fn:
                if not f.endswith(('.c', '.h', '.hpp', '.cpp', '.py', '.sh')):
                    continue
                t = read(os.path.join(dp, f))
                for m in re.finditer(r'getenv\s*\(\s*"([^"]+)"', t):
                    names.add(m.group(1))
                for m in re.finditer(
                        r'environ(?:\.get)?\s*[\(\[]\s*["\']([^"\']+)', t):
                    names.add(m.group(1))
    return names


def doc_pages():
    """The tracked docs/ pages, in path order.

    Driven by the git index rather than a worktree walk: the internal notes in
    .gitignore sit on the author's disk and nowhere else, so a walk would read
    pages a clean clone does not have.
    """
    tracked = tracked_pages()
    out = [os.path.join(ROOT, rel) for rel in tracked
           if os.path.isfile(os.path.join(ROOT, rel))]
    return sorted(out)


def tracked_pages():
    """The docs/ pages git actually tracks, so the walk can be held to it."""
    try:
        out = subprocess.run(
            ['git', '-C', ROOT, 'ls-files', 'docs/*.md', 'docs/**/*.md'],
            capture_output=True, text=True).stdout
    except OSError:
        return set()
    return {line.strip() for line in out.splitlines()
            if line.strip().endswith('.md')}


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


def resolves(name, names):
    """A trailing underscore or star means "some member of this family"."""
    if SIMPLE.match(name) and not name.endswith('_'):
        return name in names
    prefix = name.rstrip('*')
    return any(n.startswith(prefix) and n != prefix for n in names)


def code_tokens(path):
    """Yield (lineno, token) for AEAD_* names inside C/C++ code fences.

    A fenced example is code the reader may copy, so it is held to the same
    rule as prose.  Only C-family fences are checked: a `console` or `sh`
    block shows output or a command line, where a name may legitimately be a
    string, a title or a file path.  Round 786 measured both sides: across
    docs/ the C-family fences held 478 AEAD_* mentions with 2 unresolved, and
    no fence of any other language held an unresolved name.
    """
    code_langs = {'c', 'h', 'cpp', 'c++', 'cc', 'hpp', 'objc'}
    in_fence = False
    lang = ''
    with io.open(path, encoding='utf-8', errors='replace') as fh:
        for lineno, raw in enumerate(fh, 1):
            stripped = raw.lstrip()
            if stripped.startswith('```'):
                if not in_fence:
                    in_fence = True
                    lang = stripped[3:].strip().lower()
                else:
                    in_fence = False
                    lang = ''
                continue
            if not in_fence:
                continue
            if lang and lang not in code_langs:
                continue
            for m in TOKEN.finditer(raw):
                yield lineno, m.group(0)


def main():
    allowed = header_names()
    if not allowed:
        print('RESULT: FAIL -- no public header names found; the scan is not '
              'working')
        return 1
    extra = cmake_names() | env_names()
    allowed |= extra
    pages = doc_pages()
    if not pages:
        print('RESULT: FAIL -- no pages under docs/; the scan is not working')
        return 1

    # The walked set must equal the tracked set, or a defect can hide in the
    # difference.  Round 787 found two pages that were present on disk but
    # excluded from the repository: the gate was reading files a clean clone
    # does not have, so it checked more on the author's machine than in CI.
    tracked = tracked_pages()
    walked_rel = {os.path.relpath(p, ROOT).replace('\\', '/') for p in pages}
    missed = tracked - walked_rel
    spurious = walked_rel - tracked
    if missed or spurious:
        print('=== public-identifier gate: scope mismatch ===')
        for p in sorted(missed):
            print('  FAIL tracked but not walked: %s' % p)
        for p in sorted(spurious):
            print('  FAIL walked but not tracked: %s' % p)
        return 1

    fails = []
    checked = 0
    fenced = 0
    for path in pages:
        rel = os.path.relpath(path, ROOT).replace('\\', '/')
        for lineno, token in prose_tokens(path):
            token = token.rstrip('*')
            if not token or token == 'AEAD_':
                continue
            checked += 1
            if not resolves(token, allowed):
                fails.append('%s:%d: names %s, which no public header, build '
                             'file or getenv() declares' % (rel, lineno, token))
        for lineno, token in code_tokens(path):
            token = token.rstrip('*')
            if not token or token == 'AEAD_':
                continue
            fenced += 1
            if not resolves(token, allowed):
                fails.append('%s:%d: code example names %s, which no public '
                             'header, build file or getenv() declares'
                             % (rel, lineno, token))

    if fails:
        print('=== public-identifier gate: %d problem(s) ===' % len(fails))
        for m in fails:
            print('  FAIL', m)
        return 1
    if fenced == 0:
        print('RESULT: FAIL -- no AEAD_* names found in any code fence; the '
              'fence scan is not working')
        return 1
    print('RESULT: PASS -- %d AEAD_* name(s) in %d docs pages and %d in code '
          'examples all resolve to a public header, a CMake option, a compile '
          'flag or a getenv() literal' % (checked, len(pages), fenced))
    return 0


if __name__ == '__main__':
    sys.exit(main())

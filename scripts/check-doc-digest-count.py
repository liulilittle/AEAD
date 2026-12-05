#!/usr/bin/env python3
# Digest-count gate: a page that says "the N algorithms" or "all N algorithms"
# about digests must state the number the enum actually defines.
#
# Round 790 found docs/guide/digests.{en,zh}.md claiming "The 16 algorithms"
# and listing 16 rows, while include/aead/aead_digest.h defines 18 real
# algorithms between the NONE sentinel and the COUNT sentinel. SM3 and
# Ascon-Hash256 were simply missing from the table. The same stale 16 also
# appeared in docs/build.md, describing what the C++ wrapper test covers, when
# that test loops over every value below AEAD_DIGEST_COUNT.
#
# The authority is the enum, not the metadata table: a new algorithm is added
# to the enum first, and a doc that says "all N" is making a claim about that
# enum.
import io
import os
import re
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
HEADER = os.path.join(ROOT, 'include/aead/aead_digest.h')
DOCS = os.path.join(ROOT, 'docs')

# "18 algorithms" and "all 18 algorithms", in the digest context only.  The
# surrounding word keeps the pattern away from unrelated counts.  The PQ pages
# contain "FIPS-203 algorithms" and "FIPS-204 Algorithms 6/7/8": there the
# number is part of a standard's name, not a count, and the "all N" / heading
# filter in main() already rejects them.  They are not skipped by file, because
# round 793 showed an excluded page lets "all 17 algorithms" pass unnoticed.
# The Chinese pages say "N 种算法", the same claim, which must be checked too --
# round 790's mutation found an English-only pattern would let a wrong Chinese
# heading through.
COUNT_CLAIM = re.compile(
    r'\b(\d{1,3})\s+(?:digest\s+)?algorithms?\b', re.I)
CN_CLAIM = re.compile(u'(\\d{1,3})\\s*种算法')
# A cross-reference that names the digest library by size: "18 digests and
# XOFs" / "18 种摘要与 XOF".  Distinct from the "all N algorithms" heading
# form because the noun is "digest", not "algorithm".
XREF_CLAIM = re.compile(r'(\d{1,3})\s+digests?\b', re.I)
XREF_CN_CLAIM = re.compile(u'(\\d{1,3})\\s*种摘要')


def digest_count():
    """Number of real algorithms: members strictly between NONE and COUNT."""
    if not os.path.isfile(HEADER):
        return None
    txt = io.open(HEADER, encoding='utf-8', errors='replace').read()
    m = re.search(r'typedef\s+enum\s+aead_digest_alg\s*\{(.*?)\}',
                  txt, re.S)
    if not m:
        return None
    body = m.group(1)
    members = re.findall(r'\bAEAD_DIGEST_[A-Z0-9_]+\b', body)
    real = [x for x in members
            if x not in ('AEAD_DIGEST_NONE', 'AEAD_DIGEST_COUNT')]
    return len(real)


def pages():
    """The tracked docs/ pages, in path order.

    Driven by the git index: the internal notes named in .gitignore exist only
    on the author's disk, so a worktree walk would check pages a clean clone
    does not have.  Round 794 replaced the hand-kept exclusion list with this.
    """
    tracked = tracked_pages()
    out = [os.path.join(ROOT, rel) for rel in tracked
           if os.path.isfile(os.path.join(ROOT, rel))]
    return sorted(out)


def tracked_pages():
    try:
        out = subprocess.run(
            ['git', '-C', ROOT, 'ls-files', 'docs/*.md', 'docs/**/*.md'],
            capture_output=True, text=True).stdout
    except OSError:
        return set()
    return {line.strip() for line in out.splitlines()
            if line.strip().endswith('.md')}


def prose(path):
    in_fence = False
    with io.open(path, encoding='utf-8', errors='replace') as fh:
        for lineno, raw in enumerate(fh, 1):
            if raw.lstrip().startswith('```'):
                in_fence = not in_fence
                continue
            if in_fence:
                continue
            yield lineno, raw


def main():
    actual = digest_count()
    if actual is None:
        print('RESULT: FAIL -- cannot read the aead_digest_alg enum from '
              'include/aead/aead_digest.h; the parser is not working')
        return 1
    if actual < 2:
        print('RESULT: FAIL -- the enum has %d real member(s); the parser is '
              'not working' % actual)
        return 1

    checked = 0
    fails = []
    scanned = set()
    for path in pages():
        rel = os.path.relpath(path, ROOT).replace('\\', '/')
        scanned.add(rel)
        for lineno, raw in prose(path):
            line = raw.strip()
            candidates = [(int(m.group(1)), m) for m in
                          COUNT_CLAIM.finditer(line)]
            candidates += [(int(m.group(1)), m) for m in
                           CN_CLAIM.finditer(line)]
            candidates += [(int(m.group(1)), m) for m in
                           XREF_CLAIM.finditer(line)]
            candidates += [(int(m.group(1)), m) for m in
                           XREF_CN_CLAIM.finditer(line)]
            for n, _m in candidates:
                # Only a claim that this is the whole set is checkable: the
                # text must say "all", be a section heading "The N
                # algorithms" / "N 种算法", or be a cross-reference that
                # names the whole library ("— N digests and XOFs").  The last
                # form was ungated until round 806: docs/api/aead_kdf.{en,zh}.md
                # both pointed at aead_digest.h as "16 digests" while the enum
                # defined 18, and neither the "all N" nor the heading pattern
                # matched a bullet link.
                if not (re.search(r'\ball\s+%d\b' % n, line, re.I)
                        or re.match(r'^#+\s*(?:The\s+)?\d+\s+'
                                    r'(?:digest\s+)?algorithms?', line, re.I)
                        or re.match(u'^#+\\s*\\d+\\s*种算法', line)
                        or re.search(r'[-\u2014]\s*%d\s+digests?\b' % n, line, re.I)
                        or re.search(u'[-\u2014]\\s*%d\\s*种摘要' % n, line)):
                    continue
                checked += 1
                if n != actual:
                    fails.append('%s:%d: claims %d, the enum defines %d'
                                 % (rel, lineno, n, actual))

    if checked == 0:
        print('RESULT: FAIL -- no "all N algorithms" claim found; the parser is '
              'not working')
        return 1

    # The pages actually read must equal the pages the index lists.  Without
    # this, a tracked page that is missing from the worktree (deleted, or a
    # case-folding rename) drops out silently: round 795 removed
    # docs/guide/digests.en.md and the gate still passed, with one claim fewer.
    missed = tracked_pages() - scanned
    if missed:
        print('=== digest-count gate: scope mismatch ===')
        for p in sorted(missed):
            print('  FAIL tracked but not readable: %s' % p)
        return 1

    if fails:
        print('=== digest-count gate: %d problem(s) ===' % len(fails))
        for f in fails:
            print('  FAIL', f)
        return 1
    print('RESULT: PASS -- %d claim(s) all state the %d algorithms the enum '
          'defines' % (checked, actual))
    return 0


if __name__ == '__main__':
    sys.exit(main())

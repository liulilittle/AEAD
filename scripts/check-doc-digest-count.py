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
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
HEADER = os.path.join(ROOT, 'include/aead/aead_digest.h')
DOCS = os.path.join(ROOT, 'docs')

# "18 algorithms" and "all 18 algorithms", in the digest context only.  The
# surrounding word keeps the pattern away from unrelated counts (the PQ pages
# talk about NIST algorithm suites).  The Chinese pages say "N 种算法", which
# is the same claim and must be checked too -- round 790's mutation found the
# English-only pattern would let a wrong Chinese heading through.
COUNT_CLAIM = re.compile(
    r'\b(\d{1,3})\s+(?:digest\s+)?algorithms?\b', re.I)
CN_CLAIM = re.compile(u'(\\d{1,3})\\s*种算法')
SKIP_DIRS = {'.git', 'build', 'reports', 'superpowers', '__pycache__',
             'node_modules'}
SKIP_FILES = {'performance.md', 'perf-floor-gate.md'}
# Pages where "N algorithms" means something else (PQ parameter sets, cipher
# modes).  Each entry must name the reason.
UNRELATED = {
    'docs/api/aead_pq.en.md': 'NIST PQ algorithm suite count, not digests',
    'docs/api/aead_pq_sig.en.md': 'FIPS-204/205 suite count, not digests',
}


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
    out = []
    for dp, dn, fn in os.walk(DOCS):
        dn[:] = [d for d in dn if d not in SKIP_DIRS and not d.startswith('.')]
        for f in sorted(fn):
            if f.endswith('.md') and f not in SKIP_FILES:
                out.append(os.path.join(dp, f))
    return out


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
    for path in pages():
        rel = os.path.relpath(path, ROOT).replace('\\', '/')
        if rel in UNRELATED:
            continue
        for lineno, raw in prose(path):
            line = raw.strip()
            candidates = [(int(m.group(1)), m) for m in
                          COUNT_CLAIM.finditer(line)]
            candidates += [(int(m.group(1)), m) for m in
                           CN_CLAIM.finditer(line)]
            for n, _m in candidates:
                # Only a claim that this is the whole set is checkable: the
                # text must say "all", or be a section heading "The N
                # algorithms" / "N 种算法".
                if not (re.search(r'\ball\s+%d\b' % n, line, re.I)
                        or re.match(r'^#+\s*(?:The\s+)?\d+\s+'
                                    r'(?:digest\s+)?algorithms?', line, re.I)
                        or re.match(u'^#+\\s*\\d+\\s*种算法', line)):
                    continue
                checked += 1
                if n != actual:
                    fails.append('%s:%d: claims %d, the enum defines %d'
                                 % (rel, lineno, n, actual))

    if checked == 0:
        print('RESULT: FAIL -- no "all N algorithms" claim found; the parser is '
              'not working')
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

#!/usr/bin/env python3
# C++ wrapper-count gate: every count printed in the docs/build.md wrapper table
# must equal what the sources actually contain.
#
# The table states five countable facts about two test programs:
#
#   cxx_wrapper | 21   -- the AEAD_TEST blocks in test_cxx_wrapper.cpp.
#   cxx_throw   |  4   -- the AEAD_TEST blocks in test_cxx_throw.cpp.
#   all 8 AEAD constructions -- the entries of g_cases[], which is the table the
#        one-shot round-trip test walks.
#   streaming parity vs one-shot (GCM/CCM/EAX/OCB/ChaCha20) -- five modes.
#        Four are exercised by cxx_aead_stream_parity's stream_parity() calls;
#        ChaCha20-Poly1305 has its own test because it goes through the ccp
#        context path.  So the claim is the union of those two tests.
#   all 17 owners / all 22 owners -- destructor zeroisation and runtime sizeof.
#        17 is the AEAD_CHECK(destroyed_bytes_are_zero<T>()) lines in the
#        wrapper test.  22 is the exact-size static_asserts in aead.hpp,
#        `sizeof(...) == AEAD_*_BYTES`.  A 23rd static_assert compares against
#        `5u * sizeof(void *)` with `<=`, a bound rather than a context owner,
#        so it is excluded by requiring `==` against a named AEAD_*_BYTES.
#
# None of these was checked by a gate.  Round 790 found the digest count on the
# same line had gone stale; the rest were verified by hand in round 791 and
# left unguarded, which is how the digest one rotted in the first place.
import io
import os
import re
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
DOC = os.path.join(ROOT, 'docs/build.md')
HPP = os.path.join(ROOT, 'include/aead/aead.hpp')
WRAPPER = os.path.join(ROOT, 'tests/cxx/test_cxx_wrapper.cpp')
THROW = os.path.join(ROOT, 'tests/cxx/test_cxx_throw.cpp')

ZEROISED = re.compile(r'AEAD_CHECK\(\s*destroyed_bytes_are_zero<\s*([a-z_0-9:]+)\s*>')
EXACT_SIZE = re.compile(
    r'static_assert\(\s*sizeof\(\s*::aead::([a-z_0-9]+)\s*\)\s*==\s*'
    r'AEAD_[A-Z0-9_]+_BYTES')
# The one-shot table: every entry starts with the mode enum.
CASES_ENTRY = re.compile(r'^\s*\{\s*AEAD_MODE_[A-Z0-9_]+,', re.M)
# stream_parity("<label>", AEAD_MODE_<MODE>, ...) inside the parity test.
STREAM_PARITY = re.compile(r'stream_parity\(\s*"[^"]*"\s*,\s*AEAD_MODE_([A-Z0-9_]+)')
# An AEAD_TEST block runs from its header to the next one.
TEST_BLOCK = re.compile(r'AEAD_TEST\(\s*([a-z_0-9]+)\s*\)\s*\{')


def read(path):
    if not os.path.isfile(path):
        return None
    return io.open(path, encoding='utf-8', errors='replace').read()


def test_count(text):
    return len(re.findall(r'\bAEAD_TEST\(', text))


def mode_name(enum_member):
    """AEAD_MODE_CHACHA20_POLY1305 -> ChaCha20-Poly1305, as the doc spells it."""
    tail = enum_member[len('AEAD_MODE_'):]
    parts = tail.split('_')
    out = []
    for p in parts:
        if p.isdigit():
            out.append(p)
        elif p == 'POLY1305':
            out.append('Poly1305')
        elif p == 'CHACHA20':
            out.append('ChaCha20')
        elif p == 'GCM':
            out.append('GCM')
        elif p == 'CCM':
            out.append('CCM')
        else:
            out.append(p.capitalize())
    return '-'.join(out)


def parity_mode_names(text):
    """The AEAD modes the streaming-parity coverage actually names.

    Two sources.  First the stream_parity() calls, which all live in
    cxx_aead_stream_parity.  Second, a test that streams one mode through the
    ccp context path: it must call init_stream, seal and compare the two
    outputs, because a test that only asserts streaming is refused also calls
    init_stream and must not count.
    """
    modes = set(m.group(1) for m in STREAM_PARITY.finditer(text))
    for m in TEST_BLOCK.finditer(text):
        start = m.end()
        nxt = TEST_BLOCK.search(text, start)
        body = text[start:nxt.start() if nxt else len(text)]
        if not ('init_stream' in body and '.seal(' in body
                and 'AEAD_CHECK_EQ_MEM' in body):
            continue
        for mm in re.finditer(r'AEAD_MODE_([A-Z0-9_]+)', body):
            modes.add(mm.group(1))
    return modes


def actual_counts():
    """Every count the table claims, derived from source."""
    wrapper, throw, hpp = read(WRAPPER), read(THROW), read(HPP)
    if wrapper is None or throw is None or hpp is None:
        return None
    cases = len(CASES_ENTRY.findall(wrapper))
    parity_modes = parity_mode_names(wrapper)
    return {
        'wrapper_tests': test_count(wrapper),
        'throw_tests': test_count(throw),
        'constructions': cases,
        'parity_modes': len(parity_modes),
        'zeroised': len(set(m.group(1).strip()
                            for m in ZEROISED.finditer(wrapper))),
        'exact_size': len(set(m.group(1) for m in EXACT_SIZE.finditer(hpp))),
    }


def wrapper_row(text):
    """The row whose first cell is exactly cxx_wrapper.

    The index table above it also contains the token, in a cell that lists both
    programs, so the match has to be anchored on the cell, not the substring.
    """
    for raw in text.splitlines():
        if re.match(r'\|\s*`cxx_wrapper`\s*\|', raw):
            return raw
    return None


def throw_row(text):
    for raw in text.splitlines():
        if re.match(r'\|\s*`cxx_throw`\s*\|', raw):
            return raw
    return None


def doc_claims(text):
    """Return a dict of the documented counts, or None where absent."""
    claims = {}
    w = wrapper_row(text)
    t = throw_row(text)
    if w is None or t is None:
        return None
    m = re.search(r'\|\s*`cxx_wrapper`\s*\|\s*(\d{1,3})\s*\|', w)
    if m:
        claims['wrapper_tests'] = int(m.group(1))
    m = re.search(r'\|\s*`cxx_throw`\s*\|\s*(\d{1,3})\s*\|', t)
    if m:
        claims['throw_tests'] = int(m.group(1))
    m = re.search(r'all\s+(\d{1,3})\s+AEAD\s+constructions?', w, re.I)
    if m:
        claims['constructions'] = int(m.group(1))
    m = re.search(r'streaming\s+parity\s+vs\s+one-shot\s*\(([^)]*)\)', w, re.I)
    if m:
        claims['parity_modes'] = len([x for x in m.group(1).split('/') if x.strip()])
    m = re.search(r'zeroisation\s+for\s+all\s+(\d{1,3})\s+owners?', w, re.I)
    if m:
        claims['zeroised'] = int(m.group(1))
    m = re.search(r'runtime\s+`?sizeof`?\s+checks\s+for\s+all\s+'
                  r'(\d{1,3})\s+owners?', w, re.I)
    if m:
        claims['exact_size'] = int(m.group(1))
    return claims


LABELS = {
    'wrapper_tests': ('cxx_wrapper test count', 'AEAD_TEST blocks in '
                      'test_cxx_wrapper.cpp'),
    'throw_tests': ('cxx_throw test count', 'AEAD_TEST blocks in '
                    'test_cxx_throw.cpp'),
    'constructions': ('AEAD construction count', 'entries of g_cases[]'),
    'parity_modes': ('streaming parity mode count', 'modes the parity tests '
                     'exercise'),
    'zeroised': ('zeroisation owner count', 'destroyed_bytes_are_zero<> calls'),
    'exact_size': ('sizeof owner count', 'exact-size static_asserts'),
}


def main():
    doc = read(DOC)
    if doc is None:
        print('RESULT: FAIL -- cannot read docs/build.md; the scan is not '
              'working')
        return 1
    actual = actual_counts()
    if actual is None:
        print('RESULT: FAIL -- cannot read the wrapper test, the throw test or '
              'the header; the scan is not working')
        return 1
    for key in ('wrapper_tests', 'throw_tests', 'constructions', 'zeroised'):
        if actual[key] < 1:
            print('RESULT: FAIL -- parsed %s from source; the parser is not '
                  'working' % LABELS[key][0])
            return 1

    claims = doc_claims(doc)
    if claims is None:
        print('RESULT: FAIL -- docs/build.md no longer has the cxx_wrapper and '
              'cxx_throw table rows; the parser is not working')
        return 1
    if not claims:
        print('RESULT: FAIL -- the wrapper row no longer states any count; the '
              'parser is not working')
        return 1

    fails = []
    for key in sorted(claims):
        if claims[key] != actual[key]:
            label, origin = LABELS[key]
            fails.append('docs/build.md: %s is %d, the source has %d (%s)'
                         % (label, claims[key], actual[key], origin))

    if fails:
        print('=== cxx count gate: %d problem(s) ===' % len(fails))
        for f in fails:
            print('  FAIL', f)
        return 1
    print('RESULT: PASS -- all %d documented C++ wrapper counts match the '
          'sources (%s)'
          % (len(claims),
             ', '.join('%s=%d' % (k, claims[k]) for k in sorted(claims))))
    return 0


if __name__ == '__main__':
    sys.exit(main())

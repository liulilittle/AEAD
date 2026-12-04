#!/usr/bin/env python3
# C++ wrapper-count gate: the two owner counts printed in docs/build.md must
# equal what the header and the test actually contain.
#
# docs/build.md describes the cxx_wrapper test as covering "all 17 owners" for
# destructor zeroisation and "all 22 owners" for runtime sizeof checks. Both
# are countable facts:
#
#   17 = the AEAD_CHECK(destroyed_bytes_are_zero<T>()) lines in
#        tests/cxx/test_cxx_wrapper.cpp.
#   22 = the exact-size static_asserts in include/aead/aead.hpp, i.e.
#        `static_assert(sizeof(...) == AEAD_*_BYTES, ...)`.  A 23rd
#        static_assert compares a size against `5u * sizeof(void *)` with
#        `<=`, which is a bound rather than a context owner, so it is excluded
#        by requiring `==` against a named AEAD_*_BYTES constant.
#
# Neither number was checked by any gate: adding a wrapper type or a new
# zeroisation check would leave the sentence stale, exactly as the digest count
# did before round 790.
import io
import os
import re
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
DOC = os.path.join(ROOT, 'docs/build.md')
HPP = os.path.join(ROOT, 'include/aead/aead.hpp')
TEST = os.path.join(ROOT, 'tests/cxx/test_cxx_wrapper.cpp')

ZEROISED = re.compile(r'AEAD_CHECK\(\s*destroyed_bytes_are_zero<\s*([a-z_0-9:]+)\s*>')
EXACT_SIZE = re.compile(
    r'static_assert\(\s*sizeof\(\s*::aead::([a-z_0-9]+)\s*\)\s*==\s*'
    r'AEAD_[A-Z0-9_]+_BYTES')
DOC_CLAIM = re.compile(
    r'all\s+(\d{1,3})\s+owners?\s+for\s+(?:runtime\s+)?[`\w ]*sizeof|'
    r'zeroisation\s+for\s+all\s+(\d{1,3})\s+owners?', re.I)


def actual_counts():
    if not os.path.isfile(TEST) or not os.path.isfile(HPP):
        return None, None
    test_txt = io.open(TEST, encoding='utf-8', errors='replace').read()
    hpp_txt = io.open(HPP, encoding='utf-8', errors='replace').read()
    zeroised = len(set(m.group(1).strip() for m in ZEROISED.finditer(test_txt)))
    exact = len(set(m.group(1) for m in EXACT_SIZE.finditer(hpp_txt)))
    return zeroised, exact


def doc_claims():
    """Return (zeroisation_count, sizeof_count) claimed on the wrapper row."""
    if not os.path.isfile(DOC):
        return None, None
    for raw in io.open(DOC, encoding='utf-8', errors='replace'):
        if 'cxx_wrapper' not in raw:
            continue
        line = raw
        z = re.search(r'zeroisation\s+for\s+all\s+(\d{1,3})\s+owners?',
                      line, re.I)
        s = re.search(r'runtime\s+`?sizeof`?\s+checks\s+for\s+all\s+'
                      r'(\d{1,3})\s+owners?', line, re.I)
        if z or s:
            return (int(z.group(1)) if z else None,
                    int(s.group(1)) if s else None)
    return None, None


def main():
    a_zero, a_exact = actual_counts()
    if a_zero is None:
        print('RESULT: FAIL -- cannot read the C++ wrapper test or header; the '
              'scan is not working')
        return 1
    if a_zero < 1 or a_exact < 1:
        print('RESULT: FAIL -- found %d zeroisation check(s) and %d exact-size '
              'assert(s); the parsers are not working' % (a_zero, a_exact))
        return 1

    d_zero, d_exact = doc_claims()
    if d_zero is None and d_exact is None:
        print('RESULT: FAIL -- docs/build.md no longer states either owner '
              'count; the parser is not working')
        return 1

    fails = []
    if d_zero is not None and d_zero != a_zero:
        fails.append('docs/build.md: zeroisation claims %d owners, the test '
                     'has %d destroyed_bytes_are_zero<> calls'
                     % (d_zero, a_zero))
    if d_exact is not None and d_exact != a_exact:
        fails.append('docs/build.md: sizeof check claims %d owners, the header '
                     'has %d exact-size static_asserts'
                     % (d_exact, a_exact))

    if fails:
        print('=== wrapper-count gate: %d problem(s) ===' % len(fails))
        for f in fails:
            print('  FAIL', f)
        return 1
    print('RESULT: PASS -- the documented owner counts match the %d '
          'zeroisation checks and %d exact-size asserts'
          % (a_zero, a_exact))
    return 0


if __name__ == '__main__':
    sys.exit(main())

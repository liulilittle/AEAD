#!/usr/bin/env python3
# SP299: test 3 FAIL -- why?  The gate reports the value as
# '--mode='bogus'' (with the '=' attached).  The value parser splits on '='
# only for the flag token; but the doc writes `--mode bogus` (space form).
# Wait -- the FAIL message says `--mode='bogus'` -- that's the space form
# being rendered with '='.  Actually the issue: the gate's value extraction
# for `--mode bogus` takes args[i+1]='bogus'.  But the message shows
# '--mode='bogus'' which is the *display* format.
# The real problem: --mode validator is enum {fast,slow} and 'bogus' is
# rejected -- that's CORRECT.  But test 3 uses --jobs 4 on script b.sh,
# and the gate ALSO scanned v.md (from test 2) which still has --mode bogus.
# The gate scans ALL docs in the fixture, so v.md's bogus value fails too.
# Test 3's own assertion is polluted by test 2's fixture.
# Fix: test 3 should use a separate fixture dir, or clear v.md.
import io, os
p = '/mnt/f/AEAD/.opencode/tmp/sp299_selftest.sh'
s = io.open(p, encoding='utf-8', newline='').read()
# add rm of v.md before test 3
s = s.replace(
    'echo\n=== 3. negation pattern',
    'rm -f "$FIX/docs/build/v.md"\n\necho\n=== 3. negation pattern')
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('selftest fixed')


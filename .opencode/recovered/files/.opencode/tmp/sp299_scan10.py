#!/usr/bin/env python3
# SP299: why does MUTANT C survive the selftest?
# The selftest's b.sh case body is ''|*[!0-9]*):
#   tok='' -> skipped by 'tok == ""'
#   tok='*[!0-9]*' -> skipped by startswith('*')
# So vals is EMPTY -> enum branch not taken -> numeric guard -> positive_int.
# MUTANT C (if vals:) also sees vals empty -> same result.
# The negation flag is only needed when the body has a LITERAL token like
# "''" that is NOT skipped.  But the gate skips tok == "''" via
# 'tok == "" or tok == "*"' -- wait, "''" != "".  Let me re-check:
#   tok == ''  (empty string) vs tok == "''" (two quote chars)
# The body token is "''" (two single quotes) -> tok == "''" -> negation=True.
# With MUTANT C (no negation check), tok == "''" -> vals.add("''") -> enum {''}.
# So MUTANT C SHOULD make --jobs enum {''} and test 3 should FAIL.
# But it survived!  Why?  Maybe the selftest's b.sh body differs.
import io
p = '/mnt/f/AEAD/.opencode/tmp/sp299_selftest.sh'
s = io.open(p, encoding='utf-8', newline='').read()
i = s.find('=== 3.')
print(s[i:i+700])


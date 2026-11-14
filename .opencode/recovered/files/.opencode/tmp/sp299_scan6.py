#!/usr/bin/env python3
# SP299: --jobs guard is `case "${JOBS}" in ''|*[!0-9]*) echo error; exit 2 ;; esac`
# + `[ "${JOBS}" -gt 0 ]`.  The gate's enum-extraction sees the case body and
# collects the pattern tokens: `''` and `*[!0-9]*`.  It drops `*[!0-9]*`
# (starts with '*'), leaving enum {''} -> --jobs 4 is "not legal".
# The gate should recognise this pattern as a NUMERIC guard, not an enum.
# The `[ "${JOBS}" -gt 0 ]` guard is on the NEXT line (line 72), outside the
# case block -- the gate's numeric-guard regex looks for ${VAR}...-eq|-gt
# on the SAME line ([^\n]*), so it misses the separate-line guard.
import io, re
p = '/mnt/f/AEAD/scripts/build-wsl.sh'
txt = io.open(p, encoding='utf-8', errors='replace').read()
var = 'JOBS'
# the gate's numeric-guard regex
pat = r'\$\{?%s\}?[^\n]*\-eq|\$\{?%s\}?[^\n]*(\-le|\-ge|\-gt|\-lt)' % (var, var)
print('numeric guard match:', bool(re.search(pat, txt)))
# the case block
m = re.search(r'case\s+"\$\{?%s\}?"\s+in(.*?)esac' % var, txt, re.S)
print('case block:', repr(m.group(1).strip()[:80]) if m else None)


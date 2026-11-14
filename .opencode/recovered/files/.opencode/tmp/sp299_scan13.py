#!/usr/bin/env python3
# SP299: MUTANT C still gives positive_int for b.sh --jobs.  Why?
# The token loop: for tok in vm.group(1).split('|'):
#   body line: "''|*[!0-9]*) echo ..."
#   vm.group(1) = "''|*[!0-9]*"  -> split('|') = ["''", "*[!0-9]*"]
#   tok="''" -> not skipped by 'tok == "" or tok == "*" or startswith("*")'
#            -> MUTANT C: vals.add("''") -> vals = {"''"}
#   tok="*[!0-9]*" -> startswith("*") -> skipped
# So vals = {"''"} -> enum {''} -> --jobs 4 rejected.
# But the result says positive_int!  So the case body regex must not be
# matching, OR the var name differs.
# Check: b.sh's case is `case "${JOBS}" in` -- the gate's regex is
# r'case\s+"\$\{?%s\}?"\s+in' % var where var comes from flag_to_var.
# flag_to_var maps --jobs -> JOBS (from `--jobs) shift; JOBS="${1:-}"`).
# But the gate's consumes check requires `shift` AND `${1` on the same line.
# b.sh line: '    --jobs) shift; JOBS="${1:-}" ;;' -> has shift and ${1 -> ok.
# So var=JOBS.  Then the case regex should match.
# Let me print the actual case block the gate sees.
import importlib.util, re, io
spec = importlib.util.spec_from_file_location(
    'g', '/mnt/f/AEAD/scripts/check-doc-values.py')
g = importlib.util.module_from_spec(spec)
spec.loader.exec_module(g)
p = '/mnt/f/AEAD/.opencode/tmp/sp299-selftest/scripts/b.sh'
txt = io.open(p, encoding='utf-8', errors='replace').read()
m = re.search(r'case\s+"\$\{?JOBS\}?"\s+in(.*?)esac', txt, re.S)
print('case block:', repr(m.group(1)) if m else None)
# and flag_to_var
mm = re.search(r'(?:while\s+\[\s+\$#\s+-gt\s+0\s+\]\s*;?\s*do\s+)?'
               r'case\s+"\$\{?1(?::-[^"}]*)?\}?"\s+in(.*?)esac', txt, re.S)
print('dispatcher body:', repr(mm.group(1)[:200]) if mm else None)


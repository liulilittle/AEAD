#!/usr/bin/env bash
# Reproduce step 2's sed and inspect the result.
cd /mnt/f/AEAD || exit 1
FIX=/mnt/f/AEAD/.opencode/tmp/sp279-selftest
mut=$(sed "s#ROOT = '/mnt/f/AEAD'#ROOT = '$FIX'#" scripts/check-doc-pair-consistency.py)
printf '%s\n' "$mut" > "$FIX/gate.py"
echo "--- original WHITELIST line ---"
grep -n 'WHITELIST = {' "$FIX/gate.py"
mut2=$(printf '%s\n' "$FIX/gate.py" | sed "s|WHITELIST = {|WHITELIST = {'docs/api/x': {0}, |")
echo "--- mutated ---"
printf '%s\n' "$mut2" | grep -n 'WHITELIST = {'
echo "--- python syntax check ---"
printf '%s\n' "$mut2" > "$FIX/gate2.py"
python3 -c "import ast; ast.parse(open('$FIX/gate2.py').read())" && echo "syntax OK"


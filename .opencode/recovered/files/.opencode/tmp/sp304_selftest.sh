#!/usr/bin/env bash
# SP304: selftest for the shared blocks() helper.
set -u
ROOT=/mnt/f/AEAD
FIX="$ROOT/.opencode/tmp/sp304-selftest"
rm -rf "$FIX"
mkdir -p "$FIX/include/aead" "$FIX/docs" "$FIX/scripts"
: > "$FIX/README.md"

rc=0

echo "=== 1. real tree: all three gates PASS ==="
for g in check-doc-enums.py check-doc-structs.py check-doc-typedefs.py; do
    out=$(python3 "$ROOT/scripts/$g" 2>&1)
    r=$?
    echo "  $g: $(echo "$out" | tail -1)"
    if [ "$r" -ne 0 ]; then
        rc=1
    fi
done

echo
echo "=== 2. shared helper: every gate uses the SAME blocks object ==="
python3 - "$ROOT" <<'PYEOF'
import sys, os, importlib.util
ROOT = sys.argv[1]
sys.path.insert(0, os.path.join(ROOT, 'scripts'))
from docgate_common import blocks as shared
for gate in ['check-doc-enums.py', 'check-doc-structs.py', 'check-doc-typedefs.py']:
    spec = importlib.util.spec_from_file_location('g_' + gate.replace('.py',''), os.path.join(ROOT, 'scripts', gate))
    m = importlib.util.module_from_spec(spec)
    try:
        spec.loader.exec_module(m)
    except SystemExit:
        pass
    same = getattr(m, 'blocks', None) is shared
    print('  %-28s uses shared blocks: %s' % (gate, same))
    assert same, '%s does not use the shared blocks' % gate
print('  ok')
PYEOF
if [ $? -ne 0 ]; then
    echo "  FAIL"
    rc=1
fi

echo
echo "=== 3. mutant: change the shared blocks regex -> gates see no blocks ==="
python3 - "$FIX" <<'PYEOF'
import sys, os
FIX = sys.argv[1]
src = os.path.join('/mnt/f/AEAD', 'scripts', 'docgate_common.py')
dst = os.path.join(FIX, 'docgate_common.py')
s = open(src, encoding='utf-8').read()
s = s.replace(r"r'```[a-zA-Z]*\n(.*?)```'", r"r'~~~[a-zA-Z]*\n(.*?)~~~'")
open(dst, 'w', encoding='utf-8').write(s)
print('  mutant written')
PYEOF
python3 - "$FIX" <<'PYEOF'
import sys, os
FIX = sys.argv[1]
sys.path.insert(0, FIX)
import docgate_common as dc
n = len(dc.blocks('```c\nint x;\n```'))
print('  mutant blocks count: %d' % n)
assert n == 0, 'mutant still extracts ``` blocks'
print('  ok (mutant drops ``` blocks)')
PYEOF
if [ $? -ne 0 ]; then
    echo "  FAIL"
    rc=1
fi

echo
if [ "$rc" -eq 0 ]; then
    echo "SELFTEST: PASS"
else
    echo "SELFTEST: FAIL"
fi
exit "$rc"


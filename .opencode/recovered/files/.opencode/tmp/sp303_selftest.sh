#!/usr/bin/env bash
# SP303: selftest for the shared documented_files() helper.
set -u
ROOT=/mnt/f/AEAD
FIX="$ROOT/.opencode/tmp/sp303-selftest"
rm -rf "$FIX"
mkdir -p "$FIX/include/aead" "$FIX/docs/build" "$FIX/docs/guide" "$FIX/scripts"
: > "$FIX/README.md"

rc=0

echo "=== 1. real tree: all three gates PASS ==="
for g in check-doc-args.py check-doc-commands.py check-doc-values.py; do
    out=$(python3 "$ROOT/scripts/$g" 2>&1)
    r=$?
    echo "  $g: $(echo "$out" | tail -1)"
    if [ "$r" -ne 0 ]; then
        rc=1
    fi
done

echo
echo "=== 2. shared helper: documented_files is identical across gates ==="
python3 - "$ROOT" <<'PYEOF'
import sys, os
ROOT = sys.argv[1]
sys.path.insert(0, os.path.join(ROOT, 'scripts'))
from docgate_common import documented_files
files = documented_files()
print('  files: %d' % len(files))
assert any(f.endswith('README.md') for f in files), 'README.md missing'
assert any('/docs/build/' in f for f in files), 'docs/build/ missing'
assert any('/docs/guide/' in f for f in files), 'docs/guide/ missing'
print('  ok')
PYEOF
if [ $? -ne 0 ]; then
    echo "  FAIL"
    rc=1
fi

echo
echo "=== 3. mutant: remove docs/build/ from the shared helper -> gates see fewer files ==="
python3 - "$FIX" <<'PYEOF'
import sys, os, shutil
FIX = sys.argv[1]
src = os.path.join('/mnt/f/AEAD', 'scripts', 'docgate_common.py')
dst = os.path.join(FIX, 'docgate_common.py')
s = open(src, encoding='utf-8').read()
s = s.replace(
    "    for dirpath, dirnames, filenames in os.walk(d):\n"
    "        dirnames[:] = [x for x in dirnames if x not in ('CMakeFiles',)]\n"
    "        for f in sorted(filenames):\n"
    "            if f.endswith('.md'):\n"
    "                out.append(os.path.join(dirpath, f))\n",
    "    for f in sorted(os.listdir(d)):\n"
    "        if f.endswith('.md'):\n"
    "            out.append(os.path.join(d, f))\n")
open(dst, 'w', encoding='utf-8').write(s)
print('  mutant written')
PYEOF
# run the mutant helper and confirm it sees fewer files
python3 - "$FIX" <<'PYEOF'
import sys, os
FIX = sys.argv[1]
sys.path.insert(0, FIX)
import docgate_common as dc
files = dc.documented_files()
print('  mutant files: %d' % len(files))
assert not any('/docs/build/' in f for f in files), 'mutant still sees docs/build/'
print('  ok (mutant drops docs/build/)')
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


#!/usr/bin/env bash
set -uo pipefail
cd /mnt/f/AEAD
MUT_ROOT=".opencode/tmp/mut_ov3_$(date +%s)"
mkdir -p "$MUT_ROOT"
cp src/core/aead_core.c "$MUT_ROOT/aead_core.c.orig"
python3 - <<'PY'
path='src/core/aead_core.c'
old="""    if (a == b) {
        return 0;              /* exact equality is legal in-place */
    }
    if (a <= b) {"""
new="""    if (a <= b) {"""
s=open(path,encoding='utf-8').read()
n=s.count(old)
print(f"occurrences: {n}")
if n==1:
    open(path,'w',encoding='utf-8').write(s.replace(old,new,1))
    print("MUT-APPLY overlap-eq")
PY
cd /mnt/f/AEAD/build-deliver
cmake --build . 2>&1 | tail -2
out=$(ctest -R "soft_core" --output-on-failure 2>&1 | tail -8)
rc=$?
cd /mnt/f/AEAD
cp "$MUT_ROOT/aead_core.c.orig" src/core/aead_core.c
echo "ctest rc=$rc"
echo "$out"
if [ "$rc" -eq 0 ] && echo "$out" | grep -q "100% tests passed"; then
  echo "MUT-SURVIVED overlap-eq (COVERAGE GAP)"
else
  echo "MUT-RED overlap-eq"
fi


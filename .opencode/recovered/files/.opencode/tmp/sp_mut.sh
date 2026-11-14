#!/usr/bin/env bash
set -uo pipefail
cd /mnt/f/AEAD
MUT_ROOT=".opencode/tmp/mut_$(date +%s)"
mkdir -p "$MUT_ROOT"
pass=0; fail=0

run_case() {
  local name="$1" file="$2" old="$3" new="$4" test_regex="$5"
  cp "$file" "$MUT_ROOT/$(basename $file).orig"
  python3 - "$file" "$old" "$new" <<'PY'
import sys,re
path,old,new=sys.argv[1],sys.argv[2],sys.argv[3]
s=open(path,encoding='utf-8').read()
n=s.count(old)
if n!=1:
    print(f"MUT-SKIP {path}: {n} occurrences of old"); sys.exit(0)
open(path,'w',encoding='utf-8').write(s.replace(old,new,1))
print(f"MUT-APPLY {path}: {old!r} -> {new!r}")
PY
  local r=$?
  if [ "$r" -ne 0 ]; then
    echo "MUT-APPLY-SKIP $name ($r)"; cp "$MUT_ROOT/$(basename $file).orig" "$file"; return
  fi
  cd /mnt/f/AEAD/build-deliver
  cmake --build . --target aead_key aead_core aead_common aead_dispatch 2>/dev/null
  out=$(ctest -R "$test_regex" 2>&1 | tail -3)
  rc=$?
  cd /mnt/f/AEAD
  cp "$MUT_ROOT/$(basename $file).orig" "$file"
  if [ "$rc" -eq 0 ] && echo "$out" | grep -q "100% tests passed"; then
    echo "MUT-SURVIVED $name : $out"; fail=$((fail+1))
  else
    echo "MUT-RED $name"; pass=$((pass+1))
  fi
}

# SP411: aead_dbl_128 in aead_key.c now used; mutate the xor-0x87 mask -> mutations of aead_common.c
run_case "dbl-mask"   src/aead/aead_common.c "nlo ^= mask & 0x87u;" "nlo ^= mask & 0x1bu;" "aead_key_|aead_ocb|aead_cmac|aead_siv"
run_case "dbl-shift"  src/aead/aead_common.c "nhi = (hi << 1) | (lo >> 63);" "nhi = (hi << 1) | (lo >> 62);" "aead_key_|aead_ocb|aead_cmac|aead_siv"

# SP449: ranges_overlap a==b -> mutate back to old (<=) behavior
run_case "overlap-eq" src/core/aead_core.c "if (a == b) {\n        return 0;              /* exact equality is legal in-place */\n    }" "" "aead_|constant_time|gcm_|ocb_|xts_|siv_|cmac_"

# SP345/SP404: removed symbols — building is the test; already green above. Mutate aead_dbl_128 decl to ensure it's still needed:
run_case "dbl-decl"   src/core/aead_api_internal.h "void aead_dbl_128(uint8_t out[16], const uint8_t in[16]);" "/* void aead_dbl_128(uint8_t out[16], const uint8_t in[16]); */" "aead_key_|aead_ocb|aead_cmac|aead_siv"

echo "=== MUTATION SUMMARY: red=$pass survived=$fail ==="


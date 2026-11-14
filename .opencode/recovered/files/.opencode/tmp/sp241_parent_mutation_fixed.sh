#!/usr/bin/env bash
# CORRECTED parent-side mutation test (fixes the flawed first attempt).
# The mutant must keep test_arm_sve2_sha256.c beside the script (HERE correct)
# and break ONLY the idempotence guard in action_b, so PASS2 re-inserts.
set +e
R=/mnt/f/AEAD/.opencode/sp241-recovery
T=/mnt/f/AEAD/.opencode/tmp/sp241_parent_verify

make_stub() {
  local d="$1"; rm -rf "$d"; mkdir -p "$d/src/arm" "$d/tests/arm"
  printf 'int aead_arm_sve2_available(void);\n' > "$d/src/arm/aead_arm_internal.h"
  printf 'if(AEAD_ARM_SVE2)\n    aead_add_test(arm_sve2_chacha20_no_sve_cpu SOURCES t.c)\n    set_tests_properties(arm_sve2_chacha20_no_sve_cpu PROPERTIES ENVIRONMENT "QEMU_CPU=cortex-a53")\n    endif()\n' > "$d/tests/arm/CMakeLists.txt"
}
hash_tree() {
  cat "$1/src/arm/aead_arm_internal.h" "$1/tests/arm/CMakeLists.txt" \
      "$1/tests/arm/test_arm_sve2_sha256.c" 2>/dev/null | sha256sum | cut -d' ' -f1
}
run_twice() {
  local py="$1" d="$2" tag="$3"
  python3 "$py" "$d" > "$d/$tag.p1" 2>&1; local r1=$?
  python3 "$py" "$d" > "$d/$tag.p2" 2>&1; local r2=$?
  local h1 h2
  h1=$(hash_tree "$d")
  # capture byte hash AFTER pass1 by re-hashing a snapshot copy
  echo "  $tag pass1 rc=$r1 $(grep -c '^OK' "$d/$tag.p1") OK / $(grep -c '^SKIP' "$d/$tag.p1") SKIP"
  echo "  $tag pass2 rc=$r2 $(grep -c '^OK' "$d/$tag.p2") OK / $(grep -c '^SKIP' "$d/$tag.p2") SKIP"
  echo "  $tag header_decl_count=$(grep -c aead_arm_sve2_sha256_blocks "$d/src/arm/aead_arm_internal.h")"
  h2=$(hash_tree "$d")
  echo "$h2"
}

echo "=== CORRECTED mutation: full recovery dir copied (HERE stays valid) ==="
rm -rf "$T/mut_rec"; cp -r "$R" "$T/mut_rec"
rm -rf "$T/mut_rec/__pycache__"
# break ONLY action_b's idempotence guard: 'if DECL_MARKER in text:' -> 'if False:'
python3 - "$T/mut_rec/apply_sp241.py" <<'PY'
import sys
p = sys.argv[1]; s = open(p).read()
old = "    if DECL_MARKER in text:"
assert old in s, "guard not found"
s = s.replace(old, "    if False:", 1)
open(p, "w").write(s)
print("  mutant applied: action_b guard -> 'if False:'")
PY
echo "  verify mutant still has test file beside it: $([ -s "$T/mut_rec/test_arm_sve2_sha256.c" ] && echo YES || echo NO)"

echo
echo "--- MUTANT (broken idempotence) : expect PASS2 to CHANGE bytes = RED ---"
make_stub "$T/mut2"
python3 "$T/mut_rec/apply_sp241.py" "$T/mut2" > "$T/mut2.p1" 2>&1; r1=$?
MH1=$(hash_tree "$T/mut2")
cp "$T/mut2/src/arm/aead_arm_internal.h" "$T/mut2.h1"
cp "$T/mut2/tests/arm/CMakeLists.txt" "$T/mut2.c1"
python3 "$T/mut_rec/apply_sp241.py" "$T/mut2" > "$T/mut2.p2" 2>&1; r2=$?
MH2=$(hash_tree "$T/mut2")
echo "  mutant pass1 rc=$r1 OK=$(grep -c '^OK' "$T/mut2.p1") SKIP=$(grep -c '^SKIP' "$T/mut2.p1") header=$(grep -c aead_arm_sve2_sha256_blocks "$T/mut2/src/arm/aead_arm_internal.h")"
echo "  mutant pass2 rc=$r2 OK=$(grep -c '^OK' "$T/mut2.p2") SKIP=$(grep -c '^SKIP' "$T/mut2.p2") header=$(grep -c aead_arm_sve2_sha256_blocks "$T/mut2/src/arm/aead_arm_internal.h")"
echo "  mutant PASS1_hash=$MH1"
echo "  mutant PASS2_hash=$MH2"
[ "$MH1" != "$MH2" ] && echo "  MUTANT_RED = YES (idempotence broken: PASS2 re-inserted, bytes changed)" \
                      || echo "  MUTANT_RED = NO (!! false green / bad probe)"

echo
echo "--- REAL (guard restored) : expect PASS1==PASS2 bytes = GREEN ---"
make_stub "$T/real2"
python3 "$R/apply_sp241.py" "$T/real2" > "$T/real2.p1" 2>&1; rr1=$?
RH1=$(hash_tree "$T/real2")
python3 "$R/apply_sp241.py" "$T/real2" > "$T/real2.p2" 2>&1; rr2=$?
RH2=$(hash_tree "$T/real2")
echo "  real pass1 rc=$rr1 OK=$(grep -c '^OK' "$T/real2.p1") SKIP=$(grep -c '^SKIP' "$T/real2.p1") header=$(grep -c aead_arm_sve2_sha256_blocks "$T/real2/src/arm/aead_arm_internal.h")"
echo "  real pass2 rc=$rr2 OK=$(grep -c '^OK' "$T/real2.p2") SKIP=$(grep -c '^SKIP' "$T/real2.p2") header=$(grep -c aead_arm_sve2_sha256_blocks "$T/real2/src/arm/aead_arm_internal.h")"
[ "$RH1" = "$RH2" ] && echo "  REAL_GREEN = YES (byte-identical)" || echo "  REAL_GREEN = NO"

echo
echo "=== VERDICT ==="
if [ "$MH1" != "$MH2" ] && [ "$RH1" = "$RH2" ]; then
  echo "  MUTATION_VALID: red->green PROVEN with a correctly-constructed mutant"
else
  echo "  MUTATION_INVALID: probe flawed, must NOT claim completion"
fi
echo DONE


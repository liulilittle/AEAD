#!/usr/bin/env bash
# Parent-side INDEPENDENT verification of the SP241 recovery assets.
# Fresh stub trees, real vs mutant apply_sp241.py, byte-idempotence, mutation red->green.
# Read-only w.r.t. the deliverables (mutant is a copy under tmp/).
set +e
R=/mnt/f/AEAD/.opencode/sp241-recovery
T=/mnt/f/AEAD/.opencode/tmp/sp241_parent_verify
rm -rf "$T"; mkdir -p "$T"

echo "=== [1] 4 deliverables stat-verified ==="
for f in run_sp241_checks.sh apply_sp241.py test_arm_sve2_sha256.c README.md; do
  if [ -s "$R/$f" ]; then echo "  OK    $f  $(wc -l < "$R/$f")L / $(wc -c < "$R/$f")B"; else echo "  FAIL  $f MISSING/EMPTY"; fi
done

echo "=== [2] static: py_compile + bash -n ==="
python3 -m py_compile "$R/apply_sp241.py" && echo "  PY_COMPILE_OK" || echo "  PY_COMPILE_FAIL"
bash -n "$R/run_sp241_checks.sh" && echo "  BASH_N_OK" || echo "  BASH_N_FAIL"
rm -rf "$R/__pycache__"

make_stub() {
  local d="$1"; rm -rf "$d"; mkdir -p "$d/src/arm" "$d/tests/arm"
  printf 'int aead_arm_sve2_available(void);\n' > "$d/src/arm/aead_arm_internal.h"
  printf 'if(AEAD_ARM_SVE2)\n    aead_add_test(arm_sve2_chacha20_no_sve_cpu SOURCES t.c)\n    set_tests_properties(arm_sve2_chacha20_no_sve_cpu PROPERTIES ENVIRONMENT "QEMU_CPU=cortex-a53")\n    endif()\n' > "$d/tests/arm/CMakeLists.txt"
}

run_apply() {
  local py="$1" d="$2" tag="$3"
  python3 "$py" "$d" > "$d/$tag.log" 2>&1
  local rc=$?
  echo "  $tag rc=$rc  OK=$(grep -c '^OK' "$d/$tag.log") SKIP=$(grep -c '^SKIP' "$d/$tag.log") ABORT=$(grep -c '^ABORT' "$d/$tag.log")"
  echo "  $tag header_decl=$(grep -c aead_arm_sve2_sha256_blocks "$d/src/arm/aead_arm_internal.h") cmake_add_test=$(grep -c 'add_test(NAME arm_sve2_sha256' "$d/tests/arm/CMakeLists.txt") test_copied=$([ -s "$d/tests/arm/test_arm_sve2_sha256.c" ] && echo yes || echo no)"
  grep -E '^(OK|SKIP|ABORT|== done)' "$d/$tag.log" | sed 's/^/      /'
}

hash_tree() {
  cat "$1/src/arm/aead_arm_internal.h" "$1/tests/arm/CMakeLists.txt" "$1/tests/arm/test_arm_sve2_sha256.c" 2>/dev/null | sha256sum | cut -d' ' -f1
}

echo "=== [3] REAL apply: PASS1/PASS2 byte-idempotence (fresh stub) ==="
make_stub "$T/real"
run_apply "$R/apply_sp241.py" "$T/real" pass1
H1=$(hash_tree "$T/real")
run_apply "$R/apply_sp241.py" "$T/real" pass2
H2=$(hash_tree "$T/real")
echo "  REAL_GREEN: $([ "$H1" = "$H2" ] && echo YES_BYTES_IDENTICAL || echo NO)"
echo "  endif @ $(grep -n 'endif()' "$T/real/tests/arm/CMakeLists.txt" | head -1 | cut -d: -f1) ; last entry @ $(grep -n 'arm_sve2_sha256_gate_closed' "$T/real/tests/arm/CMakeLists.txt" | head -1 | cut -d: -f1) (entry must be < endif)"

echo "=== [4] MUTANT apply: break DECL_MARKER -> idempotence must turn RED ==="
mkdir -p "$T/mutant_py"
sed 's/^DECL_MARKER = .*/DECL_MARKER = "__NEVER_MATCH_PARENT_MUTANT__"/' "$R/apply_sp241.py" > "$T/mutant_py/apply_sp241.py"
echo "  mutant line: $(grep '^DECL_MARKER' "$T/mutant_py/apply_sp241.py")"
make_stub "$T/mut"
run_apply "$T/mutant_py/apply_sp241.py" "$T/mut" mpass1
M1=$(hash_tree "$T/mut")
run_apply "$T/mutant_py/apply_sp241.py" "$T/mut" mpass2
M2=$(hash_tree "$T/mut")
echo "  MUTANT_RED: $([ "$M1" != "$M2" ] && echo YES_PASS2_CHANGED_BYTES || echo NO_FALSE_GREEN)"

echo "=== [5] run_sp241_checks.sh sha256 (self-consistency vs subagent report) ==="
sha256sum "$R/run_sp241_checks.sh" | sed 's/^/  /'
echo "  reported: bfdb2b073086217f7e24df8e50783989eff739355331b5ee49359ab11051579f"

echo "=== [6] contract cross-check: 4 ctest names + env match between apply & run ==="
for n in arm_sve2_sha256_force_sve arm_sve2_sha256_no_sve_cpu arm_sve2_sha256_gate_closed; do
  a=$(grep -c "$n" "$R/apply_sp241.py"); b=$(grep -c "$n" "$R/run_sp241_checks.sh")
  echo "  $n : apply=$a run=$b"
done

echo "=== [7] source tree still absent (no false 'restored' claim) ==="
[ -d /mnt/f/AEAD/src ] && echo "  src PRESENT" || echo "  src ABSENT -> SP241 runtime verification UNVERIFIED"
echo DONE


#!/usr/bin/env bash
# Self-test apply_sp241.py against a minimal fake tree. Proves the one-command
# resume path works and is idempotent. NO touch to any real AEAD file.
set +e
RECV=/mnt/f/AEAD/.opencode/sp241-recovery
R=/mnt/f/AEAD/.opencode/tmp/sp241-selftest/fake-aead
rm -rf "$R"
mkdir -p "$R/src/arm" "$R/tests/arm"
: > "$R/CMakeLists.txt"
: > "$R/src/arm/sve2_kernels.c"
: > "$R/tests/arm/test_arm_sve2_chacha20.c"
printf '%s\n' 'int aead_arm_sve2_available(void);' > "$R/src/arm/aead_arm_internal.h"
{
  echo '        # chacha20 no-sve sibling (anchor)'
  echo '        add_test(NAME arm_sve2_chacha20_no_sve_cpu COMMAND test_arm_sve2_chacha20)'
  echo '        set_tests_properties(arm_sve2_chacha20_no_sve_cpu PROPERTIES'
  echo '            ENVIRONMENT "QEMU_CPU=cortex-a53"'
  echo '            LABELS "unit"'
  echo '            TIMEOUT 300'
  echo '            FAIL_REGULAR_EXPRESSION "FAILED")'
  echo '    endif()'
} > "$R/tests/arm/CMakeLists.txt"

echo "================ PASS 1: apply onto pristine fake tree ================"
python3 "$RECV/apply_sp241.py" "$R"; echo "rc1=$?"

echo
echo "================ VERIFY inserts ================"
echo "-- test file present?"
[ -f "$R/tests/arm/test_arm_sve2_sha256.c" ] && echo OK || echo MISSING
echo "-- header decl present? (expect 1)"
grep -c 'aead_arm_sve2_sha256_blocks' "$R/src/arm/aead_arm_internal.h"
echo "-- cmake entries present? (expect 4)"
grep -c 'add_test(NAME arm_sve2_sha256' "$R/tests/arm/CMakeLists.txt"
echo "-- cmake anchor still intact (expect 1)?"
grep -c 'arm_sve2_chacha20_no_sve_cpu' "$R/tests/arm/CMakeLists.txt"
echo "-- endif still present (expect 1)?"
grep -c '    endif()' "$R/tests/arm/CMakeLists.txt"

echo
echo "================ PASS 2: idempotency (re-apply, expect all SKIP) ================"
python3 "$RECV/apply_sp241.py" "$R"; echo "rc2=$?"
echo "-- header decl count still 1? (no double insert)"
grep -c 'aead_arm_sve2_sha256_blocks' "$R/src/arm/aead_arm_internal.h"
echo "-- cmake entries still 4? (no double insert)"
grep -c 'add_test(NAME arm_sve2_sha256' "$R/tests/arm/CMakeLists.txt"

echo
echo "================ CMake structure around the insert ================"
grep -n 'arm_sve2_sha256\|arm_sve2_chacha20_no_sve_cpu\|    endif()' "$R/tests/arm/CMakeLists.txt"
echo "DONE self-test"


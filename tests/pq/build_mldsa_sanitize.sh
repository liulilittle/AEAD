#!/usr/bin/env bash
# ASan + UBSan build of the ML-DSA test and probes.
#
# Uses the same source set as build_mldsa_standalone.sh, with the project's
# sanitizer flags.  The full CMake sanitizer tree cannot be used right now
# because unrelated translation units in the shared tree do not link under
# ASan (the x86 benchmarks), so this links only what ML-DSA needs.
set -eu
cd /mnt/f/AEAD || exit 1

WARN="-Wall -Wextra -Wpedantic -Werror -Wshadow -Wconversion -Wsign-conversion -Wcast-align -Wstrict-prototypes -Wmissing-prototypes"
SAN="-fsanitize=address,undefined -fno-omit-frame-pointer -fno-sanitize-recover=all"
OUT=build/mldsa-san
mkdir -p "$OUT"

CORE="src/soft/pq_mldsa.c src/soft/pq_keccak.c src/core/aead_core.c tests/pq/pq_stubs.c"
HARNESS="tests/harness/runner.c tests/harness/hexio.c tests/harness/backend_log.c"

echo "== build (ASan+UBSan)"
gcc -std=c99 -O1 -g -Iinclude -Isrc/core -Itests/pq -Itests/harness \
    $WARN $SAN -o "$OUT/test_mldsa" tests/pq/test_mldsa.c $HARNESS $CORE
gcc -std=c99 -O1 -g -Iinclude -Isrc/core -Itests/pq -Itests/harness \
    $WARN $SAN -o "$OUT/stress_mldsa" tests/pq/stress_mldsa.c \
    tests/harness/hexio.c $CORE

echo
echo "== run test_mldsa (full KAT, negative and property tests)"
ASAN_OPTIONS=detect_leaks=1:abort_on_error=0 \
UBSAN_OPTIONS=print_stacktrace=1 \
    "$OUT/test_mldsa"

echo
echo "== run stress_mldsa (MLDSA_STRESS_ROUNDS=${MLDSA_STRESS_ROUNDS:-2000})"
ASAN_OPTIONS=detect_leaks=1:abort_on_error=0 \
UBSAN_OPTIONS=print_stacktrace=1 \
MLDSA_STRESS_ROUNDS="${MLDSA_STRESS_ROUNDS:-2000}" "$OUT/stress_mldsa"

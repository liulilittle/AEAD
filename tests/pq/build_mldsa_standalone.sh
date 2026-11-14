#!/usr/bin/env bash
# Standalone build of the ML-DSA test and probes.
#
# The shared CMake tree can be transiently unbuildable while another agent is
# editing an unrelated translation unit (the x86 ChaCha20 kernels at the time
# of writing).  ML-DSA depends on none of that, so this script links exactly
# the sources it needs: pq_mldsa.c, pq_keccak.c, the core helpers, the harness
# and the stubs that replace the dispatch layer.
set -eu
cd /mnt/f/AEAD || exit 1

WARN="-Wall -Wextra -Wpedantic -Werror -Wshadow -Wconversion -Wsign-conversion -Wcast-align -Wstrict-prototypes -Wmissing-prototypes"
OUT=build/mldsa-standalone
mkdir -p "$OUT"

CORE="src/soft/pq_mldsa.c src/soft/pq_keccak.c src/core/aead_core.c tests/pq/pq_stubs.c"
HARNESS="tests/harness/runner.c tests/harness/hexio.c tests/harness/backend_log.c"
PROBE_HARNESS="tests/harness/hexio.c"

build() {
    local name="$1"; shift
    echo "== $name"
    gcc -std=c99 -O3 -DNDEBUG -Iinclude -Isrc/core -Itests/pq -Itests/harness \
        $WARN -o "$OUT/$name" "$@" $CORE
}

build test_mldsa tests/pq/test_mldsa.c $HARNESS
build stress_mldsa tests/pq/stress_mldsa.c $PROBE_HARNESS
build bench_mldsa tests/pq/bench_mldsa.c $PROBE_HARNESS
build kat_mldsa_mutate tests/pq/kat_mldsa_mutate.c

echo
echo "== run test_mldsa"
"$OUT/test_mldsa"

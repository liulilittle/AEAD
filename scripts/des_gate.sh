#!/usr/bin/env bash
#
# des_gate.sh -- build, correctness, differential, performance and negative-
# control gate for the bitsliced DES / DES-EDE3 kernel.
#
# Usage (from anywhere):
#   scripts/des_gate.sh
#
# The build directory is the task's independent build/sp26-des; no other
# build directory is touched.  The C0 gate is the CMake strict-warning build
# (-Werror plus the repository's warning set).  Only the suites affected by
# this change are run (DES, the x86 backend table, and the two other x86
# block kernels that share the table).
set -euo pipefail

ROOT=$(cd "$(dirname "$0")/.." && pwd)
BUILD="$ROOT/build/sp26-des"
CC=${CC:-gcc}
JOBS=${JOBS:-$(nproc)}

cd "$ROOT"

echo "== configure ($BUILD) =="
cmake -S . -B "$BUILD" -G Ninja \
    -DCMAKE_BUILD_TYPE=Release \
    -DAEAD_BUILD_TESTS=ON \
    -DAEAD_STRICT_WARNINGS=ON

echo "== build (C0 strict warnings, -Werror) =="
cmake --build "$BUILD" -j "$JOBS"

echo "== ctest: affected suites =="
ctest --test-dir "$BUILD" \
    -R '^(des|des_bitsliced|x86_backend|aesni_aria|aesni_camellia|tls_record)$' \
    --output-on-failure

echo "== OpenSSL 3.0.13 differential (>= 600 valid cases + boundary) =="
"$CC" -O3 -std=c99 -Wall -Wextra -Iinclude -Isrc/core -Isrc/x86 \
    -o "$BUILD/des_openssl_diff" tests/x86/des_openssl_diff.c \
    "$BUILD/libaead.a" -lcrypto
"$BUILD/des_openssl_diff"

echo "== interleaved A/B/B/A TSC benchmark (taskset -c 2) =="
"$CC" -O3 -std=c99 -Wall -Wextra -Iinclude -Isrc/core -Isrc/x86 \
    -o "$BUILD/bench_des_ossl" tests/x86/bench_des_ossl.c \
    "$BUILD/libaead.a" -lcrypto
taskset -c 2 "$BUILD/bench_des_ossl"

echo "== soft vs bitsliced (public API, taskset -c 2) =="
taskset -c 2 "$BUILD/tests/x86/bench_x86" | sed -n '/DES-EDE3/,/^$/p'

echo "== negative control: alternative S-box circuits =="
# -w is deliberate: the generated ANF fixture contains monomials that its own
# outputs do not use.  The library itself is still built with the strict set.
"$CC" -O3 -std=c99 -msse2 -w -o "$BUILD/bench_des_sbox_variants" \
    tests/x86/bench_des_sbox_variants.c
taskset -c 2 "$BUILD/bench_des_sbox_variants"

echo "== red/green: mutate one gate in bs_s1 =="
ORIG="$ROOT/src/x86/des_bitsliced.c"
BACKUP="$BUILD/des_bitsliced.c.orig"
cp "$ORIG" "$BACKUP"
restore() {
    cp "$BACKUP" "$ORIG"
}
trap restore EXIT

sed -i 's/vand(x22226666, x3333FFFF, x66666666);/vor(x22226666, x3333FFFF, x66666666);/' "$ORIG"
if ! grep -q 'vor(x22226666' "$ORIG"; then
    echo "mutation pattern not found" >&2
    exit 1
fi
echo "mutation: bs_s1 gate vand -> vor"
cmake --build "$BUILD" -j "$JOBS" >/dev/null
set +e
"$BUILD/tests/x86/test_des_bitsliced" > "$BUILD/red.log" 2>&1
RED=$?
set -e
echo "RED exit=$RED (expected non-zero)"
tail -n 6 "$BUILD/red.log" || true
if [ "$RED" -eq 0 ]; then
    echo "RED CONTROL FAILED: the mutant passed" >&2
    exit 1
fi

restore
trap - EXIT
cmake --build "$BUILD" -j "$JOBS" >/dev/null
set +e
"$BUILD/tests/x86/test_des_bitsliced" > "$BUILD/green.log" 2>&1
GREEN=$?
set -e
echo "GREEN exit=$GREEN (expected 0)"
tail -n 4 "$BUILD/green.log" || true
if [ "$GREEN" -ne 0 ]; then
    echo "GREEN CONTROL FAILED" >&2
    exit 1
fi

echo "== gate passed =="

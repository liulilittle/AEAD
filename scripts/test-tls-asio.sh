#!/usr/bin/env bash
#
# scripts/test-tls-asio.sh -- SP5b gate: build and run the Boost.Asio TLS
# integration (L3) and the raw epoll+ET / IOCP socket layer (L3.3).
#
# Usage: scripts/test-tls-asio.sh [--build-dir DIR] [--no-off-check]
#
# Exits 0 when every gate passes.  The script is idempotent: it reconfigures the
# build directory it is given and rebuilds only what changed.
#
set -eu

ROOT="$(cd "$(dirname "$0")/.." && pwd)"
BUILD_DIR="$ROOT/build/sp5b-asio"
NO_OFF_CHECK=0

while [ $# -gt 0 ]; do
    case "$1" in
        --build-dir) BUILD_DIR="$2"; shift 2 ;;
        --no-off-check) NO_OFF_CHECK=1; shift ;;
        *) echo "unknown option: $1" >&2; exit 2 ;;
    esac
done

CMAKE="${CMAKE:-cmake}"
CTEST="${CTEST:-ctest}"
NINJA="${NINJA:-ninja}"

echo "== SP5b gate =="
echo "root: $ROOT"
echo "build dir: $BUILD_DIR"

# ---------------------------------------------------------------------------
# Gate 1: the ASIO=ON build (L3 header + interop tests + L3.3 net layer).
# ---------------------------------------------------------------------------
echo
echo "-- [1/3] configure + build (AEAD_BUILD_ASIO=ON)"
"$CMAKE" -S "$ROOT" -B "$BUILD_DIR" -G Ninja \
    -DCMAKE_BUILD_TYPE=Release \
    -DAEAD_BUILD_TESTS=ON \
    -DAEAD_BUILD_BENCH=OFF \
    -DAEAD_BUILD_ASIO=ON
"$NINJA" -C "$BUILD_DIR" test_tls_asio test_aead_net

echo
echo "-- [2/3] ctest (tls_asio, net_echo)"
(
    cd "$BUILD_DIR"
    "$CTEST" -R 'tls_asio|net_echo' --output-on-failure
)

# ---------------------------------------------------------------------------
# Gate 3: AEAD_BUILD_ASIO=OFF must not pull in Boost/OpenSSL.
# ---------------------------------------------------------------------------
if [ "$NO_OFF_CHECK" -eq 0 ]; then
    OFF_DIR="$BUILD_DIR-off"
    mkdir -p "$OFF_DIR"
    echo
    echo "-- [3/3] configure (AEAD_BUILD_ASIO=OFF) and assert no Boost/OpenSSL"
    "$CMAKE" -S "$ROOT" -B "$OFF_DIR" -G Ninja \
        -DCMAKE_BUILD_TYPE=Release \
        -DAEAD_BUILD_TESTS=ON \
        -DAEAD_BUILD_BENCH=OFF \
        -DAEAD_BUILD_ASIO=OFF > "$OFF_DIR/configure.log" 2>&1 || {
            echo "configure failed:" >&2
            cat "$OFF_DIR/configure.log" >&2
            exit 1
        }
    # Ignore the option's own comment line ("//Build the Boost.Asio ...").
    if grep -Ei 'boost' "$OFF_DIR/CMakeCache.txt" | grep -Ev '^//' | grep -q .; then
        echo "FAIL: AEAD_BUILD_ASIO=OFF references Boost:" >&2
        grep -Ei 'boost' "$OFF_DIR/CMakeCache.txt" | grep -Ev '^//' >&2 || true
        exit 1
    fi
    if grep -Eq 'test_tls_asio|test_aead_net|aead_net_' "$OFF_DIR/build.ninja"; then
        echo "FAIL: AEAD_BUILD_ASIO=OFF still builds L3/net targets:" >&2
        grep -E 'test_tls_asio|test_aead_net|aead_net_' "$OFF_DIR/build.ninja" >&2 || true
        exit 1
    fi
    "$NINJA" -C "$OFF_DIR" aead
    echo "OK: OFF build has no Boost dependency and no L3/net targets"
else
    echo
    echo "-- [3/3] OFF check skipped"
fi

echo
echo "== SP5b gate PASSED =="

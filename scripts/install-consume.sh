#!/usr/bin/env bash
# ---------------------------------------------------------------------------
# install-and-consume gate
#
# Builds the library, installs it into a throwaway prefix, then configures and
# runs a SEPARATE downstream project against that prefix with `find_package`.
#
# Why a separate project: the in-tree test suite links `aead` directly through
# CMake targets, so it can be perfectly green while the INSTALLED package is
# unusable.  That is exactly what happened (process T98): the install tree
# carried aeadTargets.cmake but no aeadConfig.cmake, so `find_package(aead)`
# failed; CMake's project version was 0.0.0 while the header said 1.0.0; and
# install(EXPORT) exported `aead::aead_cxx` while every document says
# `aead::cxx`.
#
# The consumer uses no paths of its own -- only what the package exports.  Any
# missing file, wrong version or misnamed target fails the gate.
#
# Usage: scripts/install-consume.sh [build-dir] [jobs]
# ---------------------------------------------------------------------------
set -u

ROOT="$(cd "$(dirname "$0")/.." && pwd)"
BUILD="${1:-$ROOT/build/install-consume}"
JOBS="${2:-8}"
PREFIX="$ROOT/.opencode/tmp/install-consume"
CONSUMER_BUILD="$ROOT/.opencode/tmp/install-consume-build"

cd "$ROOT" || exit 1
fail=0

echo "=== configure + build ==="
cmake -S . -B "$BUILD" -DCMAKE_BUILD_TYPE=Release -DAEAD_BUILD_TESTS=OFF \
      -DAEAD_BUILD_BENCH=OFF > /tmp/ic_cfg.log 2>&1
if [ $? -ne 0 ]; then
    echo "RESULT: FAIL (configure; see /tmp/ic_cfg.log)"
    exit 1
fi
cmake --build "$BUILD" -j "$JOBS" > /tmp/ic_build.log 2>&1
if [ $? -ne 0 ]; then
    echo "RESULT: FAIL (build; see /tmp/ic_build.log)"
    exit 1
fi

echo "=== install into $PREFIX ==="
rm -rf "$PREFIX" "$CONSUMER_BUILD"
cmake --install "$BUILD" --prefix "$PREFIX" > /tmp/ic_inst.log 2>&1
if [ $? -ne 0 ]; then
    echo "RESULT: FAIL (install; see /tmp/ic_inst.log)"
    exit 1
fi

# The two files find_package actually looks for.
for f in aeadConfig.cmake aeadConfigVersion.cmake; do
    if [ -f "$PREFIX/lib/cmake/aead/$f" ]; then
        echo "  present: $f"
    else
        echo "  MISSING: $f"
        fail=$((fail+1))
    fi
done

# Every PUBLIC header must be installed, or a consumer cannot compile.
#
# Only .h/.hpp count.  include/aead also carries aead_tls_suites.inc, a generated
# DATA table that only src/modes/aead_tls.c includes; it is not reachable from
# any public header, so it is deliberately not installed.  Counting it made this
# gate report "installed=28 source=29" and fail on a correct tree -- the check was
# wrong, not the install rule.
INC=$(ls "$PREFIX/include/aead" 2>/dev/null | grep -cE '\.(h|hpp)$')
SRC=$(ls include/aead | grep -cE '\.(h|hpp)$')
echo "  public headers: installed=$INC source=$SRC"
if [ "$INC" -ne "$SRC" ]; then
    echo "  MISMATCH: the install tree does not carry every public header"
    diff <(ls include/aead | grep -E '\.(h|hpp)$') \
         <(ls "$PREFIX/include/aead" | grep -E '\.(h|hpp)$') | sed 's/^/    /'
    fail=$((fail+1))
fi

echo "=== configure the downstream consumer ==="
cmake -S tests/consumer -B "$CONSUMER_BUILD" \
      -DCMAKE_PREFIX_PATH="$PREFIX" > /tmp/ic_consumer.log 2>&1
if [ $? -ne 0 ]; then
    echo "RESULT: FAIL (consumer configure; see /tmp/ic_consumer.log)"
    sed -n '1,40p' /tmp/ic_consumer.log
    exit 1
fi

echo "=== build + run the consumer ==="
cmake --build "$CONSUMER_BUILD" -j "$JOBS" > /tmp/ic_cbuild.log 2>&1
if [ $? -ne 0 ]; then
    echo "RESULT: FAIL (consumer build; see /tmp/ic_cbuild.log)"
    sed -n '1,40p' /tmp/ic_cbuild.log
    exit 1
fi

( cd "$CONSUMER_BUILD" && ctest --output-on-failure > /tmp/ic_run.log 2>&1 )
if [ $? -ne 0 ]; then
    echo "RESULT: FAIL (consumer run; see /tmp/ic_run.log)"
    sed -n '1,40p' /tmp/ic_run.log
    exit 1
fi
grep -E 'tests passed|tests failed' /tmp/ic_run.log | sed 's/^/  /'

if [ "$fail" -eq 0 ]; then
    echo
    echo "RESULT: PASS (installed package is consumable: config, version, headers, C and C++ targets)"
else
    echo
    echo "RESULT: FAIL ($fail problem(s))"
fi

[ "$fail" -eq 0 ]

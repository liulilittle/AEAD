#!/usr/bin/env bash
# ---------------------------------------------------------------------------
# thread-safety gate
#
# Builds the library and the thread-safety test with ThreadSanitizer and runs
# it, with `halt_on_error=1` so that a detected race FAILS THE RUN.
#
# That option is not a detail.  TSan prints a race report and then, by default,
# lets the process finish NORMALLY -- exit status 0.  A gate that only greps for
# the absence of "WARNING: ThreadSanitizer" therefore depends on log scraping;
# a gate that checks the exit status without halt_on_error passes while racing.
# Measured during development: an injected race gave `default_exit=0` but
# `halt_on_error_exit=66`.
#
# Usage: scripts/thread-safety.sh [build-dir]
# Exit: 0 all clean, non-zero otherwise.
# ---------------------------------------------------------------------------
set -u

ROOT="$(cd "$(dirname "$0")/.." && pwd)"
BUILD="${1:-$ROOT/build/tsan}"
JOBS="${JOBS:-8}"

cd "$ROOT" || exit 1

if ! echo 'int main(void){return 0;}' | \
        ${CC:-cc} -fsanitize=thread -x c - -o /tmp/tsan_probe.$$ >/dev/null 2>&1
then
    echo "RESULT: SKIP (ThreadSanitizer not available with ${CC:-cc})"
    exit 0
fi
rm -f /tmp/tsan_probe.$$

echo "=== configuring $BUILD with -fsanitize=thread ==="
cmake -S . -B "$BUILD" \
      -DCMAKE_BUILD_TYPE=RelWithDebInfo \
      -DAEAD_BUILD_BENCH=OFF \
      -DCMAKE_C_FLAGS="-fsanitize=thread -fno-omit-frame-pointer -g" \
      -DCMAKE_CXX_FLAGS="-fsanitize=thread -fno-omit-frame-pointer -g" \
      -DCMAKE_EXE_LINKER_FLAGS="-fsanitize=thread" \
      > /tmp/tsan_cfg.log 2>&1
if [ $? -ne 0 ]; then
    echo "RESULT: FAIL (configure failed; see /tmp/tsan_cfg.log)"
    exit 1
fi

echo "=== building test_aead_thread_safety ==="
cmake --build "$BUILD" --target test_aead_thread_safety -j "$JOBS" \
      > /tmp/tsan_build.log 2>&1
if [ $? -ne 0 ]; then
    echo "RESULT: FAIL (build failed; see /tmp/tsan_build.log)"
    exit 1
fi

# The library must actually carry TSan instrumentation.  A clean run against an
# UNinstrumented library proves nothing, and that is exactly what happens if the
# sanitizer flags fail to reach the library target.
INSTR=$(nm "$BUILD/libaead.a" 2>/dev/null | grep -c '__tsan')
echo "=== library TSan instrumentation: $INSTR symbols ==="
if [ "$INSTR" -eq 0 ]; then
    echo "RESULT: FAIL (library is NOT instrumented; a clean run would be meaningless)"
    exit 1
fi

BIN="$BUILD/tests/aead/test_aead_thread_safety"
echo "=== running $BIN ==="
TSAN_OPTIONS="halt_on_error=1:exitcode=66:second_deadlock_stack=1" \
    "$BIN" > /tmp/tsan_run.log 2>&1
RC=$?
tail -4 /tmp/tsan_run.log

if [ "$RC" -ne 0 ]; then
    echo
    echo "--- ThreadSanitizer report ---"
    sed -n '/WARNING: ThreadSanitizer/,/^SUMMARY/p' /tmp/tsan_run.log | head -60
    echo
    echo "RESULT: FAIL (exit $RC; full log /tmp/tsan_run.log)"
    exit 1
fi

echo
echo "RESULT: PASS (no races, exit 0, $INSTR instrumentation points)"

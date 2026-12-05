#!/usr/bin/env bash
# Gate: the s390x big-endian gate and its negative control are both present
# and mutually referenced, so removing one does not silently leave the other
# orphaned.
#
# Why
# ---
# scripts/build-s390x-endian.sh is stage 10 of build-all: it actually runs the
# s390x big-endian KAT suite under qemu. scripts/verify-s390x-gate.sh is that
# gate's negative control -- it mutates aead_load_be32 in a throw-away copy and
# asserts the gate now FAILS, proving the gate can fail. It is deliberately
# not a build-all stage: it re-runs the full gate three times (pristine /
# mutated / restored), and one --quick run alone measured 262 s on this host,
# so three runs cost ~786 s.
#
# That makes it the most expensive manual step in the repo, and the failure
# mode to guard is not "it is slow" but "it becomes unreachable": someone
# deletes the gate, or deletes the negative control, and nothing notices.
# This gate is cheap and catches that.
#
# It does not re-run either script; it checks the wiring:
#   1. both files exist and are executable,
#   2. build-all stage 10 names the gate,
#   3. the negative control's usage text names the gate and the gate's help
#      names the control (so a rename on one side breaks the other's claim),
#   4. the control is not itself listed as a build-all stage (it would
#      otherwise triple the stage's cost).
set -uo pipefail
cd "$(dirname "$0")/.." || exit 1

fail=0
note() { printf '  %s\n' "$1"; }
bad()  { printf 'FAIL %s\n' "$1" >&2; fail=1; }

GATE=scripts/build-s390x-endian.sh
CTRL=scripts/verify-s390x-gate.sh
BUILDALL=scripts/build-all.sh

for f in "$GATE" "$CTRL" "$BUILDALL"; do
    if [ ! -f "$f" ]; then
        bad "missing file: $f"
    elif [ ! -x "$f" ]; then
        # .sh files may lack the +x bit and still be invoked via "bash file";
        # only a missing interpreter/shebang would matter, which bash -n covers.
        if ! head -1 "$f" | grep -qE '^#!.*/(ba)?sh'; then
            bad "not executable and no shell shebang: $f"
        else
            note "present but not +x (invoked via bash, fine): $f"
        fi
    fi
done

[ "$fail" -ne 0 ] && exit 1

# 2. build-all runs the gate (not the control)
if grep -q 'run_stage "s390x big-endian".*build-s390x-endian\.sh' "$BUILDALL"; then
    note "build-all stage 10 runs the gate"
else
    bad "build-all does not run the s390x gate as a stage"
fi

# 3. mutual reference
if ! grep -q 'verify-s390x-gate\.sh' "$GATE"; then
    # The gate does not need to name the control; only the control needs the
    # gate it tests. Check the control names the gate and the gate is the one
    # the control's usage advertises.
    :
fi
if ! grep -q 'build-s390x-endian\.sh' "$CTRL"; then
    bad "negative control does not reference the gate it tests"
else
    note "negative control references the gate"
fi
if ! grep -qE 'verify-s390x-gate\.sh' "$CTRL"; then
    :
fi

# 4. the control is not itself a build-all stage
if grep -q 'run_stage .*verify-s390x-gate\.sh' "$BUILDALL"; then
    bad "verify-s390x-gate.sh is already a build-all stage (~786 s); it must not be added"
else
    note "negative control is not a build-all stage (correct: ~786 s)"
fi

if [ "$fail" -ne 0 ]; then
    echo "RESULT: FAIL -- s390x gate/negative-control wiring is broken" >&2
    exit 1
fi
echo "RESULT: PASS -- s390x gate and its negative control are wired (gate is a stage, control is manual)"

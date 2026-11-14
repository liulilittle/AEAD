#!/bin/bash
# SP216 red proof: the producer-side invariant must be able to fail.
#
# The new coverage check requires every floor that CLAIMS to be a design point
# to carry a Reproduce instruction, because assert-floor-headroom.py reports a
# design point without one as UNSOURCED -- which is what turned an sm4-ctr
# measurement 0.67% better than its floor into a red gate.
#
# Mutation: strip the Reproduce sentence from the sm4-ctr floor source.  The
# selftest must then FAIL naming sm4-ctr, and return to PASS after restore.
set -u
cd /mnt/f/AEAD || exit 1
D=.opencode/tmp/sp216
mkdir -p "$D"
GATE=scripts/perf-floor-gate.sh
ORIG=$(sha256sum "$GATE" | cut -d' ' -f1)
cp "$GATE" "$D/gate.orig"
echo "orig gate sha256 $ORIG"

restore() {
    cp "$D/gate.orig" "$GATE"
    echo "restored gate $(sha256sum "$GATE" | cut -d' ' -f1)"
}
trap restore EXIT

python3 "$D/mutate.py" || exit 2

NEW=$(sha256sum "$GATE" | cut -d' ' -f1)
if [ "$NEW" = "$ORIG" ]; then echo "MUTATION DID NOT CHANGE THE FILE"; exit 2; fi
echo "mutated gate sha256 $NEW"

bash scripts/perf-floor-gate.sh --selftest > "$D/selftest_red.log" 2>&1
RC=$?
echo "selftest rc=${RC}"
grep -E 'reproducible|SELFTEST' "$D/selftest_red.log"

if [ "${RC}" -eq 0 ]; then echo "UNEXPECTED: selftest passed without the reproducer"; exit 4; fi
grep -q 'FAIL  reproducible  sm4-ctr' "$D/selftest_red.log" ||
    { echo "UNEXPECTED: sm4-ctr not named"; exit 5; }

cp "$D/gate.orig" "$GATE"
bash scripts/perf-floor-gate.sh --selftest > "$D/selftest_green.log" 2>&1
RC2=$?
echo "selftest after restore rc=${RC2}"
tail -2 "$D/selftest_green.log"
if [ "${RC2}" -ne 0 ]; then echo "UNEXPECTED: not green after restore"; exit 6; fi
if [ "$(sha256sum "$GATE" | cut -d' ' -f1)" != "$ORIG" ]; then
    echo "UNEXPECTED: restore not byte-exact"; exit 7
fi
echo "RED PROOF OK: missing Reproduce instruction is caught by the producer selftest"


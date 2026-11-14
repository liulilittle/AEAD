#!/bin/bash
# SP213 red proof part 2: the gate must fail CLOSED.
#
# R2  extraction failure (no matching sources) must be RESULT: FAIL, not PASS.
# R3  a compiled dummy with no expectation must be RESULT: FAIL naming it.
#
# Both cases run a throw-away copy of the gate.  The copy must sit one level
# below the repository root, because the script derives ROOT_DIR from its own
# location (ROOT = dirname(SCRIPT_DIR)); .opencode/tmp is two levels down and
# would make it read the wrong tree.  The real gateway and tree are untouched.
set -u
cd /mnt/f/AEAD || exit 1
D=.opencode/tmp/sp213
GATEDIR=.sp213-red
mkdir -p "$D" "$GATEDIR"
GATE=scripts/verify-isa-flags.sh
ORIG_GATE=$(sha256sum "$GATE" | cut -d' ' -f1)
cp "$GATE" "$D/gate.orig"

run_case() {  # $1=tag $2=absolute python mutator
    local tag="$1" mut="$2" copy="$GATEDIR/gate_$1.sh" rc
    cp "$D/gate.orig" "$copy"
    python3 "$mut" "$copy" || { echo "MUTATOR $tag FAILED"; return 9; }
    if [ "$(sha256sum "$copy" | cut -d' ' -f1)" = "${ORIG_GATE}" ]; then
        echo "MUTANT $tag DID NOT CHANGE THE GATE"
        return 9
    fi
    bash "$copy" --work "build/sp213-red-$tag" > "$D/red_$tag.log" 2>&1
    rc=$?
    echo "== $tag: rc=${rc}"
    grep -E 'FAIL|RESULT:' "$D/red_$tag.log" | head -6
    return 0
}

cat > "$D/mut_failopen.py" <<'PY'
import io, sys
p = sys.argv[1]
s = io.open(p, encoding='utf-8', newline='').read()
a = 'flags_for "${WORK}/build-x86" "src/x86"'
b = 'flags_for "${WORK}/build-x86" "src/nonexistent"'
if a not in s:
    print('anchor missing'); raise SystemExit(1)
io.open(p, 'w', encoding='utf-8', newline='').write(s.replace(a, b, 1))
PY

cat > "$D/mut_nocase.py" <<'PY'
import io, sys
p = sys.argv[1]
s = io.open(p, encoding='utf-8', newline='').read()
a = '    "src/x86/plain_baseline.c"\n'
b = '    "src/x86/plain_baseline.c"\n    "src/x86/foo_shani.c"\n'
if a not in s:
    print('anchor missing'); raise SystemExit(1)
io.open(p, 'w', encoding='utf-8', newline='').write(s.replace(a, b, 1))
PY

run_case failopen "$PWD/$D/mut_failopen.py"
if grep -q 'per-file option extraction failed' "$D/red_failopen.log"; then
    echo "R2 OK: extraction failure reported (fail-closed)"
else
    echo "R2 BROKEN"
fi

run_case nocase "$PWD/$D/mut_nocase.py"
if grep -q 'foo_shani.c has no expectation' "$D/red_nocase.log"; then
    echo "R3 OK: unasserted dummy reported"
else
    echo "R3 BROKEN"
fi

if [ "$(sha256sum "$GATE" | cut -d' ' -f1)" = "${ORIG_GATE}" ]; then
    echo "real gate untouched ($ORIG_GATE)"
else
    echo "REAL GATE CHANGED"; exit 3
fi
rm -rf "$GATEDIR"
echo "cleaned up ${GATEDIR}"


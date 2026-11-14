#!/bin/bash
# SP213 red proof (corrected: the OLD gate must live in scripts/ so that its
# ROOT_DIR resolves to /mnt/f/AEAD).
#
# Three per-file options are made wrong in CMakeLists.txt:
#   1. sha3_bmi.c loses -funroll-loops          (SP212)
#   2. sha512_avx2.c loses -fschedule-insns     (SP210)
#   3. sha512_ce.c gets the wrong -march= value (ARM, compile-clean but wrong)
#
# OLD gate on that tree must be green (0 problems: it cannot see any of them);
# NEW gate must report exactly three failures naming the three files.
# CMakeLists.txt and scripts/verify-isa-flags.sh are restored byte-exactly.
set -u
cd /mnt/f/AEAD || exit 1
D=.opencode/tmp/sp213
mkdir -p "$D"

ORIG=$(sha256sum CMakeLists.txt | cut -d' ' -f1)
NEWSHA=$(sha256sum scripts/verify-isa-flags.sh | cut -d' ' -f1)
cp CMakeLists.txt "$D/CMakeLists.orig"
cp scripts/verify-isa-flags.sh "$D/verify-isa-flags.new"
cp .opencode/backups/verify-isa-flags.sh.sp213 "$D/verify-isa-flags.old"
echo "orig CMakeLists sha256   $ORIG"
echo "new gate sha256          $NEWSHA"

restore_all() {
    cp "$D/CMakeLists.orig" CMakeLists.txt
    cp "$D/verify-isa-flags.new" scripts/verify-isa-flags.sh
    echo "restored CMakeLists $(sha256sum CMakeLists.txt | cut -d' ' -f1)"
    echo "restored gate       $(sha256sum scripts/verify-isa-flags.sh | cut -d' ' -f1)"
}
trap restore_all EXIT

python3 - <<'PY'
import io
P = 'CMakeLists.txt'
s = io.open(P, encoding='utf-8', newline='').read()
subs = [
    ('            set(_opts -mbmi -funroll-loops)\n',
     '            set(_opts -mbmi)\n'),
    ('                list(APPEND _opts -fschedule-insns)\n',
     '                # mutated: -fschedule-insns removed\n'),
    ('                set(_opts -march=armv8.2-a+sha3)\n',
     '                set(_opts -march=armv8.2-a+sha3+sm4)\n'),
]
for a, b in subs:
    if a not in s:
        print('MUTATION ANCHOR MISSING:', repr(a))
        raise SystemExit(1)
    s = s.replace(a, b, 1)
io.open(P, 'w', encoding='utf-8', newline='').write(s)
print('three mutations applied')
PY
if [ $? -ne 0 ]; then exit 2; fi

MUT=$(sha256sum CMakeLists.txt | cut -d' ' -f1)
if [ "$MUT" = "$ORIG" ]; then echo "MUTATION DID NOT CHANGE THE FILE"; exit 2; fi
echo "mutated sha256           $MUT"

echo "== OLD gate on the mutated tree"
cp "$D/verify-isa-flags.old" scripts/verify-isa-flags.sh
bash scripts/verify-isa-flags.sh --work build/sp213-oldmut > "$D/old_gate.log" 2>&1
OLD_RC=$?
echo "old gate rc=${OLD_RC} (0 = cannot see any of the three)"
grep -E 'RESULT:|FAIL' "$D/old_gate.log" | tail -5

echo "== NEW gate on the mutated tree"
cp "$D/verify-isa-flags.new" scripts/verify-isa-flags.sh
bash scripts/verify-isa-flags.sh --work build/sp213-newmut > "$D/new_gate.log" 2>&1
NEW_RC=$?
echo "new gate rc=${NEW_RC} (1 = sees them)"
grep -E 'FAIL|RESULT:' "$D/new_gate.log"

if [ "${OLD_RC}" -ne 0 ]; then echo "UNEXPECTED: old gate failed too"; exit 4; fi
if [ "${NEW_RC}" -eq 0 ]; then echo "UNEXPECTED: new gate passed the mutants"; exit 5; fi
NFAIL=$(grep -c '^  FAIL' "$D/new_gate.log")
if [ "${NFAIL}" -ne 3 ]; then echo "UNEXPECTED: ${NFAIL} failures, wanted 3"; exit 6; fi
echo "RED PROOF OK: old gate blind to 3 mutants, new gate reports exactly 3"


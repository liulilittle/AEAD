#!/bin/bash
# SP214 red proof: the static/shared flag parity must be asserted.
#
# Mutation: wrap the set_source_files_properties() call in
#     if(NOT target STREQUAL "aead_shared")
# so the shared library silently loses every per-file option while the static
# library (which every test links) keeps them.  This is the shape a real
# refactor would take -- e.g. replacing the directory-scoped property with a
# target-scoped option -- and it is invisible to every existing test.
#
# Expected: the pre-SP214 gate PASSes (it never looked at aead_shared.dir);
# the SP214 gate FAILs with parity failures; CMakeLists is restored exactly.
set -u
cd /mnt/f/AEAD || exit 1
D=.opencode/tmp/sp214
mkdir -p "$D"

ORIG=$(sha256sum CMakeLists.txt | cut -d' ' -f1)
cp CMakeLists.txt "$D/CMakeLists.orig"
cp scripts/verify-isa-flags.sh "$D/gate.new"
cp .opencode/backups/verify-isa-flags.sh.sp214 "$D/gate.old"
echo "orig CMakeLists sha256 $ORIG"

restore_all() {
    cp "$D/CMakeLists.orig" CMakeLists.txt
    cp "$D/gate.new" scripts/verify-isa-flags.sh
    echo "restored CMakeLists $(sha256sum CMakeLists.txt | cut -d' ' -f1)"
    echo "restored gate       $(sha256sum scripts/verify-isa-flags.sh | cut -d' ' -f1)"
}
trap restore_all EXIT

python3 - "$D/mutate.py" <<'PY'
import io, sys
p = 'CMakeLists.txt'
s = io.open(p, encoding='utf-8', newline='').read()
a = '''            string(REPLACE " " ";" _opt_list "${_opts}")
            set_source_files_properties("${src}" PROPERTIES
                                        COMPILE_OPTIONS "${_opt_list}")
'''
b = '''            string(REPLACE " " ";" _opt_list "${_opts}")
            if(NOT target STREQUAL "aead_shared")
                set_source_files_properties("${src}" PROPERTIES
                                            COMPILE_OPTIONS "${_opt_list}")
            endif()
'''
if a not in s:
    print('MUTATION ANCHOR MISSING'); raise SystemExit(1)
io.open(p, 'w', encoding='utf-8', newline='').write(s.replace(a, b, 1))
print('mutation applied: per-file options now static-only')
PY
if [ $? -ne 0 ]; then exit 2; fi

MUT=$(sha256sum CMakeLists.txt | cut -d' ' -f1)
if [ "$MUT" = "$ORIG" ]; then echo "MUTATION DID NOT CHANGE THE FILE"; exit 2; fi
echo "mutated sha256 $MUT"

echo "== OLD gate (pre-SP214) on the mutated tree"
cp "$D/gate.old" scripts/verify-isa-flags.sh
bash scripts/verify-isa-flags.sh --work build/sp214-oldmut > "$D/old_gate.log" 2>&1
OLD_RC=$?
echo "old gate rc=${OLD_RC}"
grep -E 'RESULT:' "$D/old_gate.log"

echo "== NEW gate (SP214) on the mutated tree"
cp "$D/gate.new" scripts/verify-isa-flags.sh
bash scripts/verify-isa-flags.sh --work build/sp214-newmut > "$D/new_gate.log" 2>&1
NEW_RC=$?
echo "new gate rc=${NEW_RC}"
grep -E 'FAIL|RESULT:' "$D/new_gate.log" | head -8

if [ "${OLD_RC}" -ne 0 ]; then echo "UNEXPECTED: old gate failed"; exit 4; fi
if [ "${NEW_RC}" -eq 0 ]; then echo "UNEXPECTED: new gate passed the mutant"; exit 5; fi
NPAR=$(grep -c 'static/shared options differ' "$D/new_gate.log" || true)
echo "parity failures reported: ${NPAR}"
if [ "${NPAR}" -lt 1 ]; then echo "UNEXPECTED: no parity failure"; exit 6; fi
echo "RED PROOF OK: static-only flags are invisible to the old gate, caught by the new one"


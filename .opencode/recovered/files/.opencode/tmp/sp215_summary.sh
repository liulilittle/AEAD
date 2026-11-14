#!/bin/bash
# SP215: summarise the seven-platform cross build after the SP212 compile-flag
# change.  maincross.sh rebuilds every platform from scratch with tests ON; its
# per-platform summary went to a lost stdout, so derive the verdict from the
# artefacts and the logs.
set -u
cd /mnt/f/AEAD || exit 1
rc=0
printf '%-12s %-4s %-4s %-6s %-6s %-8s\n' platform cfg lib err links tests
for P in aarch64 arm32 riscv64 ppc64le s390x mips64 loongarch64; do
    LOG="build/cross-$P.log"
    BD="build-deliver-$P"
    cfg=0; lib=no; err='?'; links=0; tests=0
    [ -f "$LOG" ] && cfg=$(grep -c 'Configuring done' "$LOG")
    [ -f "$BD/libaead.a" ] && lib=yes
    if [ -f "$LOG" ]; then
        err=$(grep -ci 'error:' "$LOG")
        links=$(grep -c 'Linking C executable' "$LOG")
        tests=$(find "$BD/tests" -type f -executable 2>/dev/null | wc -l)
    fi
    printf '%-12s %-4s %-4s %-6s %-6s %-8s\n' "$P" "$cfg" "$lib" "$err" "$links" "$tests"
    [ "$cfg" -ge 1 ] || rc=1
    [ "$lib" = yes ] || rc=1
    [ "$err" = 0 ] || rc=1
    [ "$tests" -ge 50 ] || rc=1
done
echo "VERDICT: $([ $rc -eq 0 ] && echo PASS || echo FAIL)"
exit $rc


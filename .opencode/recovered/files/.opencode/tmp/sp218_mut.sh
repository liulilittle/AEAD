#!/usr/bin/env bash
# SP218 mutation test for scripts/qemu-cross-suite.sh.
#
# Each mutation must make the selftest red; the restore must be byte identical.
set -u
cd /mnt/f/AEAD || exit 1
S=scripts/qemu-cross-suite.sh
orig_sha=$(sha256sum "$S" | cut -d' ' -f1)
echo "orig sha256 $orig_sha"
cp "$S" .opencode/tmp/qemu-cross-suite.orig

bad=0
mutate() {
    name="$1"; old="$2"; new="$3"
    python3 - "$old" "$new" <<'PY'
import io, sys
old, new = sys.argv[1], sys.argv[2]
p = 'scripts/qemu-cross-suite.sh'
s = io.open(p, encoding='utf-8', newline='').read()
if old not in s:
    print('ANCHOR MISSING'); raise SystemExit(1)
io.open(p, 'w', encoding='utf-8', newline='').write(s.replace(old, new, 1))
PY
    if [ $? -ne 0 ]; then
        echo "SKIP $name (anchor)"; bad=$((bad + 1)); return
    fi
    out=$(bash "$S" --selftest 2>&1); rc=$?
    if [ "$rc" -eq 0 ]; then
        echo "SURVIVED $name  <-- fake test"
        bad=$((bad + 1))
    else
        echo "RED      $name  ($(printf '%s' "$out" | grep -c '^FAIL') case(s))"
    fi
    cp .opencode/tmp/qemu-cross-suite.orig "$S"
}

mutate 'pct-ignored'  'if [ "$rc" -ne 0 ] || [ "$pct" -ne 100 ]; then' 'if [ "$rc" -ne 0 ] && false; then'
mutate 'rc-ignored'   'if [ "$rc" -ne 0 ] || [ "$pct" -ne 100 ]; then' 'if [ "$pct" -ne 100 ]; then'
mutate 'no-summary-ok' 'echo "RESULT: FAIL -- $arch: the run produced no CTest summary" >&2
        return 1' 'echo "RESULT: PASS -- $arch: nothing ran"'
mutate 'fail-list-gone' "printf '%s\\n' \"\$out\" | grep -E '^ *[0-9]+ - ' | sed 's/^ */  /' >&2" 'true'

new_sha=$(sha256sum "$S" | cut -d' ' -f1)
echo "restored sha256 $new_sha"
[ "$new_sha" = "$orig_sha" ] || { echo "RESTORE MISMATCH"; bad=$((bad + 1)); }
out=$(bash "$S" --selftest 2>&1); rc=$?
echo "green after restore rc=$rc :: $(printf '%s' "$out" | tail -1)"
[ "$rc" -eq 0 ] || bad=$((bad + 1))
echo "MUTATION RESULT: $([ "$bad" -eq 0 ] && echo PASS || echo "FAIL ($bad)")"
exit $bad


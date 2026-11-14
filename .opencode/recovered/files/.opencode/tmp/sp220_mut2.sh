set -u
cd /mnt/f/AEAD || exit 1
S=scripts/check-doc-snippets.sh
cp "$S" .opencode/tmp/doc-snips.final
sha_before=$(sha256sum "$S" | cut -d' ' -f1)

echo "== mutation: drop the sanitizer flags from the C link line"
python3 - <<'PY' || exit 1
import io
p = 'scripts/check-doc-snippets.sh'
s = io.open(p, encoding='utf-8', newline='').read()
old = ('                   ${SAN_FLAGS[@]+"${SAN_FLAGS[@]}"} "${LIB}" \\\n'
       '                   -o "${out}" 2>"${OUT_DIR}/${name}.err"; then')
new = ('                   "${LIB}" -o "${out}" 2>"${OUT_DIR}/${name}.err"; then')
if old not in s:
    print('ANCHOR MISSING'); raise SystemExit(1)
io.open(p, 'w', encoding='utf-8', newline='').write(s.replace(old, new, 1))
print('mutated')
PY

set +e
timeout 200 bash "$S" --build-dir build-c0-san --run \
    > .opencode/tmp/sp220-mut-run.log 2>&1
rc=$?
set -e
if [ "$rc" -eq 0 ]; then
    echo "SURVIVED: mutated script still reported success"
else
    echo "RED: mutated script exit=$rc ($(grep -c 'undefined reference' .opencode/tmp/sp220-mut-run.log) undefined-reference lines)"
fi

cp .opencode/tmp/doc-snips.final "$S"
sha_after=$(sha256sum "$S" | cut -d' ' -f1)
echo "restored sha matches: $([ "$sha_before" = "$sha_after" ] && echo yes || echo NO)"

echo "== green after restore"
timeout 400 bash "$S" --build-dir build-c0-san --run \
    > .opencode/tmp/sp220-green.log 2>&1
echo "rc=$?"
tail -2 .opencode/tmp/sp220-green.log


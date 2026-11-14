set -u
cd /mnt/f/AEAD || exit 1
Q="qemu-ppc64le -L /usr/powerpc64le-linux-gnu -cpu power9"
BIN=build-sha-ppc64le/tests/digest/test_digest_kat

echo "== baseline, auto dispatch"
$Q $BIN >/dev/null 2>&1; echo "   rc=$?"
for b in ppc-sha soft; do
    echo "== baseline, AEAD_DIGEST_BACKEND=$b"
    AEAD_DIGEST_BACKEND=$b $Q $BIN 2>&1 | tail -2 | sed 's/^/   /'
    echo "   rc=$?"
done

echo
echo "== now corrupt one SHA-256 round constant and repeat"
python3 - <<'PY'
import io
p='src/sp4/ppc64le_sha.c'
s=io.open(p,encoding='utf-8',newline='').read()
old='    0x428a2f98u, 0x71374491u, 0xb5c0fbcfu, 0xe9b5dba5u,\n'
assert old in s
io.open('.opencode/tmp/_ppc_orig.c','w',encoding='utf-8',newline='').write(s)
io.open(p,'w',encoding='utf-8',newline='').write(
    s.replace(old,'    0x428a2f99u, 0x71374491u, 0xb5c0fbcfu, 0xe9b5dba5u,\n',1))
print('   mutated')
PY
cmake --build build-sha-ppc64le -j16 >/dev/null 2>&1; echo "   build rc=$?"

for b in ppc-sha soft; do
    echo "== mutant, AEAD_DIGEST_BACKEND=$b"
    AEAD_DIGEST_BACKEND=$b $Q $BIN >.opencode/tmp/_kat_$b.log 2>&1
    echo "   rc=$?"
    grep -m2 -E 'FAIL|MISMATCH|mismatch' .opencode/tmp/_kat_$b.log | sed 's/^/   /'
done

cp .opencode/tmp/_ppc_orig.c src/sp4/ppc64le_sha.c
cmake --build build-sha-ppc64le -j16 >/dev/null 2>&1; echo "== restore build rc=$?"
AEAD_DIGEST_BACKEND=ppc-sha $Q $BIN >/dev/null 2>&1; echo "== restored ppc-sha rc=$?"


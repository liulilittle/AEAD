set -u
cd /mnt/f/AEAD || exit 1
echo "== real run: riscv64"
bash scripts/qemu-cross-suite.sh --build-dir build-deliver-riscv64 \
    --log build/sp218-riscv64.log
echo "rc=$?"
echo
echo "== negative: missing build dir"
out=$(bash scripts/qemu-cross-suite.sh --build-dir build-deliver-nope 2>&1); rc=$?
printf '%s\n' "$out" | tail -2; echo "rc=$rc"
echo
echo "== negative: no emulator declared"
d=.opencode/tmp/noemu-build
rm -rf "$d"; mkdir -p "$d"
printf 'CMAKE_CROSSCOMPILING_EMULATOR:STRING=\n' > "$d/CMakeCache.txt"
out=$(bash scripts/qemu-cross-suite.sh --build-dir "$d" 2>&1); rc=$?
printf '%s\n' "$out" | tail -1; echo "rc=$rc"
echo
echo "== negative: emulator binary absent"
d=.opencode/tmp/bademu-build
rm -rf "$d"; mkdir -p "$d"
printf 'CMAKE_CROSSCOMPILING_EMULATOR:STRING=qemu-no-such-arch\n' > "$d/CMakeCache.txt"
out=$(bash scripts/qemu-cross-suite.sh --build-dir "$d" 2>&1); rc=$?
printf '%s\n' "$out" | tail -1; echo "rc=$rc"


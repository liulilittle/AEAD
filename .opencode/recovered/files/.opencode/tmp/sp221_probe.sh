set -u
cd /mnt/f/AEAD || exit 1
echo "== gcc -m32 availability"
printf 'int main(void){return 0;}\n' > .opencode/tmp/m32.c
gcc -m32 .opencode/tmp/m32.c -o .opencode/tmp/m32.bin 2>.opencode/tmp/m32.err && echo "  m32 link OK" || { echo "  m32 FAILED:"; head -3 .opencode/tmp/m32.err; }
echo
echo "== qemu arm32 sysroot"
ls -d /usr/arm-linux-gnueabihf 2>/dev/null || echo "  absent"
command -v qemu-arm >/dev/null && echo "  qemu-arm present" || echo "  qemu-arm absent"
echo
echo "== arm32 build tree"
[ -d build-deliver-arm32 ] && echo "  build-deliver-arm32 exists" || echo "  absent"
grep -m1 CROSSCOMPILING build-deliver-arm32/CMakeCache.txt 2>/dev/null || true
echo
echo "== debug tree"
[ -d build-c0-debug ] && grep -E 'CMAKE_BUILD_TYPE:|AEAD_SANITIZE:|CMAKE_C_FLAGS_DEBUG:' build-c0-debug/CMakeCache.txt 2>/dev/null


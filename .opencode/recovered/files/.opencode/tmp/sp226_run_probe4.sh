set -u
cd /mnt/f/AEAD || exit 1
SRC=.opencode/tmp/sp226_probe.c

compiler_for() {
    d="$1"
    tf=$(grep -m1 '^CMAKE_TOOLCHAIN_FILE:' "$d/CMakeCache.txt" | cut -d= -f2-)
    prefix=$(grep -m1 'set(AEAD_CROSS_PREFIX' "$tf" | sed 's/.*"\(.*\)".*/\1/')
    raw=$(grep -m1 'set(CMAKE_C_COMPILER ' "$tf" | sed 's/.*set(CMAKE_C_COMPILER *//; s/ *)$//')
    case "$raw" in
        *AEAD_CROSS_PREFIX*) echo "${prefix}gcc" ;;
        *) echo "$raw" ;;
    esac
}

probe() {
    d="$1"; cc="$2"; shift 2
    bin=".opencode/tmp/sp226_probe-$(basename "$d")"
    "$cc" -std=c99 -I include "$SRC" "$d/libaead.a" -o "$bin" 2> "$bin.err"
    if [ ! -x "$bin" ]; then
        printf '%-26s COMPILE-FAIL: %s\n' "$(basename "$d")" "$(head -1 "$bin.err")"
        return
    fi
    printf '%-26s ' "$(basename "$d")"
    "$@" "$bin" 2>&1 | tr '\n' '|'
    echo
}

for d in build-deliver-aarch64 build-deliver-arm32 build-deliver-riscv64 \
         build-deliver-ppc64le build-deliver-s390x build-deliver-mips64 \
         build-deliver-loongarch64; do
    cc=$(compiler_for "$d")
    case "$d" in
        *aarch64) emu="qemu-aarch64 -L /usr/aarch64-linux-gnu" ;;
        *arm32)   emu="qemu-arm -L /usr/arm-linux-gnueabihf" ;;
        *riscv64) emu="qemu-riscv64 -L /usr/riscv64-linux-gnu -cpu rv64,v=true,zksed=true,zkn=true,zknh=true" ;;
        *ppc64le) emu="qemu-ppc64le -L /usr/powerpc64le-linux-gnu -cpu power9" ;;
        *s390x)   emu="qemu-s390x -L /usr/s390x-linux-gnu -cpu max" ;;
        *mips64)  emu="qemu-mips64 -L /usr/mips64-linux-gnuabi64 -cpu Loongson-3A4000" ;;
        *loongarch64) emu="qemu-loongarch64 -L /usr/loongarch64-linux-gnu -cpu la464" ;;
    esac
    printf '   cc=%s\n' "$cc"
    probe "$d" "$cc" $emu
done


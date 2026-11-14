set -u
cd /mnt/f/AEAD || exit 1
SRC=.opencode/tmp/sp226_probe.c

build_and_run() {
    d="$1"; shift
    cc -std=c99 -I include "$SRC" "$d/libaead.a" -o ".opencode/tmp/sp226_probe-$(basename "$d")" 2>/dev/null
    printf '%-26s ' "$(basename "$d")"
    if [ "$#" -gt 0 ]; then
        "$@" ".opencode/tmp/sp226_probe-$(basename "$d")" 2>&1 | tr '\n' '|'
    else
        ".opencode/tmp/sp226_probe-$(basename "$d")" 2>&1 | tr '\n' '|'
    fi
    echo
}

build_and_run build-deliver
build_and_run build-deliver-aarch64 qemu-aarch64 -L /usr/aarch64-linux-gnu
build_and_run build-deliver-arm32 qemu-arm -L /usr/arm-linux-gnueabihf
build_and_run build-deliver-riscv64 qemu-riscv64 -L /usr/riscv64-linux-gnu -cpu rv64,v=true,zksed=true,zkn=true,zknh=true
build_and_run build-deliver-ppc64le qemu-ppc64le -L /usr/powerpc64le-linux-gnu -cpu power9
build_and_run build-deliver-s390x qemu-s390x -L /usr/s390x-linux-gnu -cpu max
build_and_run build-deliver-mips64 qemu-mips64 -L /usr/mips64-linux-gnuabi64 -cpu Loongson-3A4000
build_and_run build-deliver-loongarch64 qemu-loongarch64 -L /usr/loongarch64-linux-gnu -cpu la464


#!/usr/bin/env bash
# Compile only the digest-layer translation units with the shipped-build flags
# (AEAD_BUILD_TESTS=OFF => no AEAD_TESTING define, no test harness include).
set -uo pipefail
cd /mnt/f/AEAD || exit 1
ROOT=/mnt/f/AEAD
mkdir -p "$ROOT/.opencode/tmp"
OUT="$ROOT/.opencode/tmp/digest-ship-obj"
rm -rf "$OUT"; mkdir -p "$OUT"

BASE=(-O3 -DNDEBUG -std=c99 -Wall -Wextra -Wpedantic -Werror -Wshadow
      -Wconversion -Wsign-conversion -Wcast-align -Wstrict-prototypes
      -Wmissing-prototypes -DAEAD_ARCH_X86_64=1 -Iinclude)

fail=0
compile() {
    local src="$1"; shift
    local obj="$OUT/$(echo "$src" | tr '/' '_').o"
    if gcc "${BASE[@]}" "$@" -c "$src" -o "$obj" 2>"$obj.err"; then
        echo "OK   $src"
    else
        echo "FAIL $src"
        sed 's/^/     ! /' "$obj.err" | head -10
        fail=1
    fi
}

compile src/soft/md5_soft.c
compile src/soft/sha1_soft.c
compile src/soft/sha256_soft.c
compile src/soft/sha512_soft.c
compile src/soft/sha3_soft.c
compile src/soft/blake2_soft.c
compile src/soft/digest_api.c
compile src/x86/sha1_shani.c -msha -mssse3 -msse4.1
compile src/x86/sha256_shani.c -msha -mssse3 -msse4.1
compile src/x86/sha512_avx2.c -mavx2 -maes -mpclmul
compile src/x86/sha3_avx512.c -mavx512f -mavx512vl -mavx512bw -mvaes -mvpclmulqdq -maes -mpclmul

echo
if [ "$fail" -ne 0 ]; then
    echo "RESULT: FAIL"
    exit 1
fi
echo "RESULT: PASS (11 digest TUs, 0 error / 0 warning with shipped flags)"

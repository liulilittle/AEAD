#!/bin/bash
# Gate: the s390x CPACF inline assembly must encode the architectural contract.
#
# Disassembly checks (falsifiable without CPACF hardware):
#   * the parameter block address must be materialised into %r1 with `lgr`
#     (a `la %r1,<register-number>` means the operand was not a register)
#   * the length operand must come from a 16-byte even/odd register pair, so
#     the instruction reads its byte count from the odd half
#
# Source check (the only way to pin operand ORDER: the compiler is free to
# pick any distinct registers, so object code cannot distinguish a swapped
# operand list):
#   * every KM/KMC template must read `%[dst],%[src]`, never `%[src],%[dst]`
#     (authoritative: Linux arch/s390/include/asm/cpacf.h:333 and
#      OpenSSL crypto/aes/asm/aes-s390x.pl:264 `km %r4,%r2`, R2=src, R4=dst)
set -u
cd "$(cd "$(dirname "$0")/.." && pwd)" || exit 1
OBJ=build/sp4-s390x/CMakeFiles/aead.dir/src/sp4/s390x.c.o
SRC=src/sp4/s390x.c
[ -f "$OBJ" ] || { echo "RESULT: SKIP (no s390x object)"; exit 0; }

D=$(s390x-linux-gnu-objdump -d --no-show-raw-insn "$OBJ" 2>/dev/null)
fail=0
check() {
    n=$(printf '%s\n' "$D" | grep -cE "$2")
    if [ "$n" -lt "$3" ]; then
        echo "FAIL: $1 (found $n, need >=$3)"
        fail=1
    else
        echo "OK:   $1 ($n)"
    fi
}

check "km present"        '\bkm[[:space:]]' 3
check "kmc present"       '\bkmc[[:space:]]' 1
check "kmctr present"     '\bkmctr[[:space:]]' 1
check "r1 loaded by lgr"  'lgr[[:space:]]+%r1,' 4

# `la %r1,<small decimal>` proves a register-number operand was used as an
# immediate displacement: the address would be bogus at run time.
if printf '%s\n' "$D" | grep -qE 'la[[:space:]]+%r1,[0-9]+$'; then
    echo "FAIL: parameter block address built with la <regnum>"
    fail=1
else
    echo "OK:   no la %r1,<decimal> address bug"
fi

# Operand ORDER, checked in the source because register allocation obscures it.
swapped=$(grep -cE '\.insn[[:space:]]+rre,%\[opc\]<<16,%\[src\],%\[dst\]' "$SRC")
if [ "$swapped" -ne 0 ]; then
    echo "FAIL: KM/KMC operand order is src,dst (must be dst,src) x$swapped"
    fail=1
else
    echo "OK:   KM/KMC operand order is dst,src"
fi
rre=$(grep -cE '\.insn[[:space:]]+rre,%\[opc\]<<16,%\[dst\],%\[src\]' "$SRC")
if [ "$rre" -lt 3 ]; then
    echo "FAIL: expected >=3 rre sites with dst,src (found $rre)"
    fail=1
else
    echo "OK:   rre dst,src sites ($rre)"
fi

# KMCTR is RRF format with four operands (dst, src, ctr) plus a zero pad.  Its
# operand order is architectural and equally easy to get wrong, but the RRE
# source check above does not see it.  Authoritative reference:
# Linux arch/s390/include/asm/cpacf.h:480 `cpacf_kmctr` emits
#   .insn rrf,%[opc] << 16,%[dst],%[src],%[ctr],0
swapped_rrf=$(grep -cE '\.insn[[:space:]]+rrf,%\[opc\]<<16,%\[src\],%\[dst\]' "$SRC")
if [ "$swapped_rrf" -ne 0 ]; then
    echo "FAIL: KMCTR operand order is src,dst (must be dst,src,ctr) x$swapped_rrf"
    fail=1
else
    rrf=$(grep -cE '\.insn[[:space:]]+rrf,%\[opc\]<<16,%\[dst\],%\[src\],%\[ctr\]' "$SRC")
    if [ "$rrf" -lt 1 ]; then
        echo "FAIL: no KMCTR rrf site with dst,src,ctr (found $rrf)"
        fail=1
    else
        echo "OK:   KMCTR operand order is dst,src,ctr ($rrf)"
    fi
fi

# KMCTR must not rely on the facility writing the counter back: the kernel
# feeds a private copy and advances its own, so a missing `cblk` copy would
# make CTR output depend on emulator behaviour.
if ! grep -qE 'cntr\.s\.even[[:space:]]*=[[:space:]]*\(unsigned long\)cblk' "$SRC"; then
    echo "FAIL: KMCTR counter operand is not the private cblk copy"
    fail=1
else
    echo "OK:   KMCTR counter operand is the private cblk copy"
fi

# Parameter-block layout differs per function code and is invisible to the
# operand-order checks above.  Authoritative: OpenSSL crypto/aes/asm/aes-s390x.pl
# :1216 `la %r1,16($sp) # parameter block - ivec || key`, i.e. KMC reads the
# chaining value from param[0..15] and the key from param[16..].  KMCTR takes
# only { key } and passes the counter as a separate operand (:1500 area).
kmc_ivec=$(grep -cE 'memcpy\(param,[[:space:]]*iv,[[:space:]]*16u\)' "$SRC")
if [ "$kmc_ivec" -lt 1 ]; then
    echo "FAIL: KMC parameter block does not start with the chaining value"
    fail=1
else
    echo "OK:   KMC parameter block starts with the chaining value ($kmc_ivec)"
fi

kmc_key_at16=$(grep -cE 'memcpy\(param \+ 16,[[:space:]]*rk,' "$SRC")
if [ "$kmc_key_at16" -lt 1 ]; then
    echo "FAIL: KMC key is not placed at param+16"
    fail=1
else
    echo "OK:   KMC key is placed at param+16 ($kmc_key_at16)"
fi

# KMCTR keeps the key at offset 0 (no chaining value in the block): a stray
# `memcpy(param, iv, ...)` inside the CTR path would corrupt the key.
ctr_param_iv=$(awk '/^void aead_s390x_aes_ctr/,/^}/' "$SRC" \
               | grep -cE 'memcpy\(param,[[:space:]]*ctr,')
if [ "$ctr_param_iv" -ne 0 ]; then
    echo "FAIL: KMCTR parameter block contains the counter (must be key only)"
    fail=1
else
    echo "OK:   KMCTR parameter block holds the key only"
fi

# CPACF reads its parameter block as doublewords, so every block must be at
# least 8-byte aligned.  A plain `uint8_t param[N]` happens to land on an
# 8-byte boundary with the compilers in use, but that is a code-generation
# heuristic, not a language guarantee: pin it in the declaration so a future
# toolchain (or an extra local) cannot silently break the contract.
bad_align=$(grep -cE 'uint8_t param\[[0-9]+\];' "$SRC")
aligned=$(grep -cE 'uint8_t param\[[0-9]+\][[:space:]]*__attribute__\(\(aligned\(8\)\)\)' "$SRC")
if [ "$bad_align" -ne 0 ]; then
    echo "FAIL: $bad_align parameter block(s) declared without aligned(8)"
    grep -nE 'uint8_t param\[[0-9]+\];' "$SRC"
    fail=1
elif [ "$aligned" -lt 3 ]; then
    echo "FAIL: expected >=3 aligned(8) parameter blocks (found $aligned)"
    fail=1
else
    echo "OK:   every parameter block is declared aligned(8) ($aligned)"
fi

# KM/KMC/KMCTR take a whole-block length operand.  OpenSSL pads short tails to
# a full block before issuing the instruction (aes-s390x.pl:1240-1248), so a
# variable length here would violate the architectural contract.  Every
# src.s.odd assignment must therefore be the literal 16.
bad_odd=$(grep -nE 'src\.s\.odd[[:space:]]*=' "$SRC" | grep -vcE '=[[:space:]]*16ul[[:space:]]*;')
if [ "$bad_odd" -ne 0 ]; then
    echo "FAIL: src.s.odd is not the literal 16 at $bad_odd site(s)"
    grep -nE 'src\.s\.odd[[:space:]]*=' "$SRC" | grep -vE '=[[:space:]]*16ul[[:space:]]*;'
    fail=1
else
    echo "OK:   every src.s.odd is the literal 16"
fi

if [ "$fail" -ne 0 ]; then
    echo "RESULT: FAIL"
    exit 1
fi
echo "RESULT: PASS"

#!/usr/bin/env bash
#
# Shared instruction-detection patterns for the QEMU verification scripts.
#
# Sourced (not executed) by:
#   scripts/qemu-verify-backend.sh
#   scripts/verify-scanner-capability.sh
#
# Two patterns are kept separate on purpose:
#   AEAD_ISA_CRYPTO_PATTERN  -- AES / PCLMUL / GFNI / SHA mnemonics
#   AEAD_ISA_VECTOR_PATTERN  -- wide vector registers (AVX/AVX-512 encodings)
# AEAD_ISA_PATTERN is their union and is what the gate uses: a wide-register hit
# means the translation unit was compiled with AVX support even if the mnemonic
# itself is not on the crypto list.
#
# The crypto pattern is anchored with (^|[^a-z]) so that "aesenc" does not match
# inside an unrelated identifier while "vaesenc" is still matched by its own
# alternative. objdump prints lowercase mnemonics, so matching is
# case-sensitive to reduce false positives from symbol names.
#
# NOTE: keep this file POSIX-sh compatible; it is sourced by bash scripts.

# GNU objdump spells the carry-less multiply variants with a suffix
# (pclmullqlqdq / vpclmulhqhqdq), so the pattern must accept them all rather
# than only the assembler mnemonic "pclmulqdq".
AEAD_ISA_CRYPTO_PATTERN='(^|[^a-z])(aesenc|aesenclast|aesdec|aesdeclast|aesimc|aeskeygenassist|vaesenc|vaesenclast|vaesdec|vaesdeclast|pclmul[a-z0-9]*|vpclmul[a-z0-9]*|gf2p8mulb|vgf2p8mulb|gf2p8affineqb|vgf2p8affineqb|gf2p8affineinvqb|vgf2p8affineinvqb|sha1rnds4|sha1msg1|sha1msg2|sha256rnds2|sha256msg1|sha256msg2)'

AEAD_ISA_VECTOR_PATTERN='(%ymm|%zmm|%xmm1[6-9]|%xmm2[0-9]|%xmm3[01])'

AEAD_ISA_PATTERN="${AEAD_ISA_CRYPTO_PATTERN}|${AEAD_ISA_VECTOR_PATTERN}"

# Families that a positive control must contain to prove the scanner is
# complete. Each entry is "<label>:<extended-regex>".
AEAD_ISA_REQUIRED_FAMILIES=(
    "aesni:aesenc"
    "pclmul:pclmul"
    "vaes:vaesenc"
    "gfni:gf2p8affineqb"
    "avx512:%zmm"
)

# Families that QEMU's TCG actually implements, i.e. those that can be proven
# with a dynamic run. As of QEMU 8.2 the `-cpu max` model exposes AES-NI,
# PCLMULQDQ, AVX2 and VAES on xmm/ymm, but NOT AVX-512, VPCLMULQDQ or GFNI
# (verified via CPUID: cpuid.7.ebx.avx512f=0, cpuid.7.ecx.vpclmulqdq=0,
# cpuid.7.ecx.gfni=0). Executing those instructions under qemu-user raises
# SIGILL, so they are covered by the static scan only.
AEAD_ISA_DYNAMIC_FAMILIES=(
    "aesni:aesenc"
    "pclmul:pclmul"
)

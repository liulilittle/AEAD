# Cross-compilation toolchain for ARM32 (AArch32, ARMv7-A) Linux using the GNU
# toolchain.
#
# Usage:
#   cmake -S . -B build/cross-arm32 \
#         -DCMAKE_TOOLCHAIN_FILE=cmake/toolchain-arm32-linux-gnueabihf.cmake \
#         -G Ninja
#
# This target builds the shared src/arm backend tree for AArch32 as well as the
# portable tree.  The kernels are written against intrinsics that exist in both
# ABIs, and the per-file ISA flags in CMakeLists.txt compile each *_ce.c/_neon.c
# with -mfpu=crypto-neon-fp-armv8 so the assembler can encode AESE/AESD/AESMC/
# VMULL.P64/SHA1H/SHA256H.  The baseline flags below stay ARMv7-A + plain NEON,
# so no crypto instruction can leak into a translation unit that is not
# explicitly compiled for the extension.
#
# What is NOT available on AArch32 (and is compiled out by each file's own
# __aarch64__ gate, degrading to a portable stub):
#   - FEAT_SHA512 (no vsha512hq_u64) -> SHA-384/512 stay on the portable path
#   - FEAT_SM4    (no vsm4eq_u32)    -> SM4 stays on the portable path
#
# Runtime selection is HWCAP-driven: NEON is AT_HWCAP bit 12, while AES/PMULL/
# SHA1/SHA2 are AT_HWCAP2 bits 0-3.  A cortex-a15 (NEON, no crypto) must run the
# same binary and select the portable backend.

set(CMAKE_SYSTEM_NAME Linux)
set(CMAKE_SYSTEM_PROCESSOR arm)

set(AEAD_CROSS_PREFIX "arm-linux-gnueabihf-" CACHE STRING
    "Cross toolchain prefix for ARM32 Linux")

set(CMAKE_C_COMPILER   "${AEAD_CROSS_PREFIX}gcc")
set(CMAKE_CXX_COMPILER "${AEAD_CROSS_PREFIX}g++")

# Baseline: ARMv7-A with NEON.  Deliberately NOT -mfpu=crypto-neon-fp-armv8:
# the portable tree must build for a plain ARMv7-A target, and the detector is
# what decides at run time whether crypto instructions may be used.
set(CMAKE_C_FLAGS_INIT   "-march=armv7-a -mfpu=neon -mfloat-abi=hard")
set(CMAKE_CXX_FLAGS_INIT "-march=armv7-a -mfpu=neon -mfloat-abi=hard")

set(CMAKE_FIND_ROOT_PATH /usr/arm-linux-gnueabihf)
set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_PACKAGE ONLY)

# Tests are executed through qemu-arm.
set(CMAKE_CROSSCOMPILING_EMULATOR
    "qemu-arm;-L;/usr/arm-linux-gnueabihf" CACHE STRING
    "Emulator used for cross-compiled tests")

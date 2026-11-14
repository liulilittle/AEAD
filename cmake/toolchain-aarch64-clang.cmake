# Cross-compilation toolchain for aarch64 Linux using clang.
#
# Requirements: clang with the aarch64 backend, plus the GNU aarch64 binutils
# and runtime (package gcc-aarch64-linux-gnu). lld is NOT required.
#
# Usage:
#   cmake -S . -B build/cross-clang-aarch64 \
#         -DCMAKE_TOOLCHAIN_FILE=cmake/toolchain-aarch64-clang.cmake \
#         -G Ninja
#
# Notes:
#   * -B<prefix> makes clang pick up the aarch64 assembler/linker instead of
#     the host ones.
#   * No --sysroot is set by default: the GNU cross toolchain already installs
#     its headers/libraries where clang expects them. Set AEAD_CROSS_SYSROOT
#     only when you have a self-contained sysroot (a bare /usr/aarch64-linux-gnu
#     directory is not one: it lacks libc.so.6 and ld-linux-aarch64.so.1).

set(CMAKE_SYSTEM_NAME Linux)
set(CMAKE_SYSTEM_PROCESSOR aarch64)

set(AEAD_CROSS_TRIPLE "aarch64-linux-gnu" CACHE STRING "Target triple")
set(AEAD_CROSS_BINUTILS_PREFIX "/usr/bin/aarch64-linux-gnu-" CACHE STRING
    "Prefix of the aarch64 binutils (as, ld, ar, ...)")
set(AEAD_CROSS_SYSROOT "" CACHE STRING
    "Optional sysroot; leave empty to use the cross toolchain's default layout")

set(CMAKE_C_COMPILER   clang)
set(CMAKE_CXX_COMPILER clang++)

set(CMAKE_C_COMPILER_TARGET   "${AEAD_CROSS_TRIPLE}")
set(CMAKE_CXX_COMPILER_TARGET "${AEAD_CROSS_TRIPLE}")

set(AEAD_CROSS_COMMON_FLAGS
    "-march=armv8-a+crypto --target=${AEAD_CROSS_TRIPLE} -B${AEAD_CROSS_BINUTILS_PREFIX}")

if(AEAD_CROSS_SYSROOT)
    string(APPEND AEAD_CROSS_COMMON_FLAGS " --sysroot=${AEAD_CROSS_SYSROOT}")
    set(CMAKE_SYSROOT "${AEAD_CROSS_SYSROOT}")
    set(CMAKE_FIND_ROOT_PATH "${AEAD_CROSS_SYSROOT}")
endif()

set(CMAKE_C_FLAGS_INIT   "${AEAD_CROSS_COMMON_FLAGS}")
set(CMAKE_CXX_FLAGS_INIT "${AEAD_CROSS_COMMON_FLAGS}")
set(CMAKE_EXE_LINKER_FLAGS_INIT "${AEAD_CROSS_COMMON_FLAGS}")

set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_PACKAGE ONLY)

set(CMAKE_CROSSCOMPILING_EMULATOR
    "qemu-aarch64;-L;/usr/aarch64-linux-gnu" CACHE STRING
    "Emulator used for cross-compiled tests")

# Cross-compilation toolchain for aarch64 Linux using the GNU toolchain.
#
# Usage:
#   cmake -S . -B build/cross-aarch64 \
#         -DCMAKE_TOOLCHAIN_FILE=cmake/toolchain-aarch64-linux-gnu.cmake \
#         -G Ninja

set(CMAKE_SYSTEM_NAME Linux)
set(CMAKE_SYSTEM_PROCESSOR aarch64)

set(AEAD_CROSS_PREFIX "aarch64-linux-gnu-" CACHE STRING
    "Cross toolchain prefix for aarch64 Linux")

set(CMAKE_C_COMPILER   "${AEAD_CROSS_PREFIX}gcc")
set(CMAKE_CXX_COMPILER "${AEAD_CROSS_PREFIX}g++")

# Baseline: ARMv8-A with the optional crypto extension (AES/SHA/PMULL).
set(CMAKE_C_FLAGS_INIT   "-march=armv8-a+crypto")
set(CMAKE_CXX_FLAGS_INIT "-march=armv8-a+crypto")

set(CMAKE_FIND_ROOT_PATH /usr/aarch64-linux-gnu)
set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_PACKAGE ONLY)

# Tests are executed through qemu-aarch64, so they must be buildable but are
# not run by CTest directly.
set(CMAKE_CROSSCOMPILING_EMULATOR
    "qemu-aarch64;-L;/usr/aarch64-linux-gnu" CACHE STRING
    "Emulator used for cross-compiled tests")

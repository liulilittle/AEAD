# MIPS64 (big-endian, n64 ABI) cross toolchain for the SP4 backend.
#
# Usage:
#   cmake -S . -B build/sp4-mips64 \
#         -DCMAKE_TOOLCHAIN_FILE=cmake/toolchain-mips64-linux-gnuabi64.cmake
#
# No MSA kernel is published: the table is portable (scalar interleaved AES +
# portable ChaCha20), so no ISA flag is required.  The cross g++ ships with a
# version suffix (-13) in this environment.
set(CMAKE_SYSTEM_NAME      Linux)
set(CMAKE_SYSTEM_PROCESSOR mips64)

set(CMAKE_C_COMPILER   mips64-linux-gnuabi64-gcc)
set(CMAKE_CXX_COMPILER mips64-linux-gnuabi64-g++-13)

set(CMAKE_FIND_ROOT_PATH /usr/mips64-linux-gnuabi64)
set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM      NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY      ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE      ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_PACKAGE      ONLY)

# Run the test suite under qemu with the MIPS64R2 model (the backend id is
# compiled unconditionally for MIPS64; its kernels are portable).
set(CMAKE_CROSSCOMPILING_EMULATOR
    "qemu-mips64;-L;/usr/mips64-linux-gnuabi64;-cpu;MIPS64R2-generic")

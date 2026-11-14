# RISC-V 64 cross toolchain for the SP4 backend.
#
# Usage:
#   cmake -S . -B build/sp4-riscv64 \
#         -DCMAKE_TOOLCHAIN_FILE=cmake/toolchain-riscv64-linux-gnu.cmake
#
# The library is C99; the cross g++ is provided for the C++11 facade tests.
# No RVV kernel is published: the table is portable (scalar interleaved AES +
# portable ChaCha20), so no ISA flag is required.
set(CMAKE_SYSTEM_NAME      Linux)
set(CMAKE_SYSTEM_PROCESSOR riscv64)

set(CMAKE_C_COMPILER   riscv64-linux-gnu-gcc)
set(CMAKE_CXX_COMPILER riscv64-linux-gnu-g++)

set(CMAKE_FIND_ROOT_PATH /usr/riscv64-linux-gnu)
set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM      NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY      ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE      ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_PACKAGE      ONLY)

# Run the test suite under qemu with the V extension enabled.  The backend id
# is gated on RVV; without it the backend falls back to soft even though its
# kernels are portable.
set(CMAKE_CROSSCOMPILING_EMULATOR
    "qemu-riscv64;-L;/usr/riscv64-linux-gnu;-cpu;rv64,v=true")

# PowerPC64LE cross toolchain for the SP4 backend.
#
# Usage:
#   cmake -S . -B build/sp4-ppc64le \
#         -DCMAKE_TOOLCHAIN_FILE=cmake/toolchain-ppc64le-linux-gnu.cmake
#
# The hardware AES kernels are compiled with -mcpu=power8 (set per-file in
# CMakeLists) so the assembler can encode vcipher/vncipher.
set(CMAKE_SYSTEM_NAME      Linux)
set(CMAKE_SYSTEM_PROCESSOR powerpc64le)

set(CMAKE_C_COMPILER   powerpc64le-linux-gnu-gcc)
set(CMAKE_CXX_COMPILER powerpc64le-linux-gnu-g++)

# The cross GCC defaults to -mcpu=power9.  The SP4 kernels are POWER8 (the
# minimum for vcipher/vncipher/vpmsumd), so the whole library is built for
# power8: the resulting binary runs on both power8 and power9, and a power7
# run (no VEC_CRYPTO) exercises the runtime fallback to soft.
set(CMAKE_C_FLAGS_INIT   "-mcpu=power8 -maltivec -mvsx")
set(CMAKE_CXX_FLAGS_INIT "-mcpu=power8 -maltivec -mvsx")

set(CMAKE_FIND_ROOT_PATH /usr/powerpc64le-linux-gnu)
set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM      NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY      ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE      ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_PACKAGE      ONLY)

# Run the test suite under qemu.  power9 is used because the prebuilt cross
# libstdc++ in this environment contains power9 instructions, so the C++11
# facade tests cannot start under -cpu power8.  The C tests are additionally
# verified under -cpu power8 (the minimum for vcipher/vncipher) by hand.
set(CMAKE_CROSSCOMPILING_EMULATOR
    "qemu-ppc64le;-L;/usr/powerpc64le-linux-gnu;-cpu;power9")

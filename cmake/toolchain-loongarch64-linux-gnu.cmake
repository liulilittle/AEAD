# LoongArch64 cross toolchain for the SP4 backend.
#
# Usage:
#   cmake -S . -B build/sp4-loongarch64 \
#         -DCMAKE_TOOLCHAIN_FILE=cmake/toolchain-loongarch64-linux-gnu.cmake
#
# There is no loongarch64 GCC cross in this environment, but clang 18 targets
# LoongArch64 and ships lsxintrin.h/lasxintrin.h.  Clang is deliberately run
# WITHOUT --sysroot: the default search path already finds
# /usr/loongarch64-linux-gnu/{include,lib}, and passing the sysroot makes the
# linker look for <sysroot>/usr/loongarch64-linux-gnu/lib/libc.so.6, which does
# not exist.  No LSX/LASX kernel is published: the table is portable (scalar
# interleaved AES + portable ChaCha20), so no ISA flag is required.
set(CMAKE_SYSTEM_NAME      Linux)
set(CMAKE_SYSTEM_PROCESSOR loongarch64)

set(CMAKE_C_COMPILER   clang)
set(CMAKE_CXX_COMPILER clang++)
set(CMAKE_C_COMPILER_TARGET   loongarch64-linux-gnu)
set(CMAKE_CXX_COMPILER_TARGET loongarch64-linux-gnu)

set(CMAKE_EXE_LINKER_FLAGS_INIT
    "-L/usr/loongarch64-linux-gnu/lib -Wl,--dynamic-linker=/usr/loongarch64-linux-gnu/lib/ld-linux-loongarch-lp64d.so.1")
set(CMAKE_SHARED_LINKER_FLAGS_INIT "${CMAKE_EXE_LINKER_FLAGS_INIT}")

set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM      NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY      ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE      ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_PACKAGE      ONLY)

# Run the test suite under qemu with the la464 model (the backend id is gated
# on LSX; its kernels are portable).
set(CMAKE_CROSSCOMPILING_EMULATOR
    "qemu-loongarch64;-L;/usr/loongarch64-linux-gnu;-cpu;la464")

# MIPS64 (big-endian, n64 ABI) cross toolchain for the SP4 backend.
#
# Usage:
#   cmake -S . -B build/sp4-mips64 \
#         -DCMAKE_TOOLCHAIN_FILE=cmake/toolchain-mips64-linux-gnuabi64.cmake
#
# The table publishes MSA AES kernels plus portable GHASH/ChaCha20/Poly1305.
# mips64.c is compiled with -mmsa only (CMakeLists.txt per-file branch); the
# -march level stays at the toolchain default mips64r2 so the object still runs
# on cores without MSA, where the file's own result-checking probe falls back
# to the portable kernels.  The cross g++ ships with a version suffix (-13) in
# this environment.
set(CMAKE_SYSTEM_NAME      Linux)
set(CMAKE_SYSTEM_PROCESSOR mips64)

set(CMAKE_C_COMPILER   mips64-linux-gnuabi64-gcc)
set(CMAKE_CXX_COMPILER mips64-linux-gnuabi64-g++-13)

set(CMAKE_FIND_ROOT_PATH /usr/mips64-linux-gnuabi64)
set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM      NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY      ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE      ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_PACKAGE      ONLY)

# Run the test suite under qemu with the MIPS64R2 model: it has no MSA, and the
# file's probe must detect that (MSA is a silent no-op there, not SIGILL) and
# fall back to the portable kernels.  The MSA path is exercised with
# -cpu Loongson-3A4000, which is the only qemu MIPS64 model in this environment
# that executes MSA; see build/sp4-mips64/REPORT.md.
set(CMAKE_CROSSCOMPILING_EMULATOR
    "qemu-mips64;-L;/usr/mips64-linux-gnuabi64;-cpu;MIPS64R2-generic")

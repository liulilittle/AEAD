# s390x cross toolchain for the SP4 backend.
#
# Usage:
#   cmake -S . -B build/sp4-s390x \
#         -DCMAKE_TOOLCHAIN_FILE=cmake/toolchain-s390x-linux-gnu.cmake
#
# No KVX/KDSA kernel is published: the table is portable (scalar interleaved
# AES + portable ChaCha20), so no vector flag is required.  The backend id is
# gated on the vector facility.
set(CMAKE_SYSTEM_NAME      Linux)
set(CMAKE_SYSTEM_PROCESSOR s390x)

set(CMAKE_C_COMPILER   s390x-linux-gnu-gcc)
set(CMAKE_CXX_COMPILER s390x-linux-gnu-g++)

set(CMAKE_FIND_ROOT_PATH /usr/s390x-linux-gnu)
set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM      NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY      ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE      ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_PACKAGE      ONLY)

# Run the test suite under qemu.  -cpu max exposes the vector facility (VX);
# the backend id is gated on it.
set(CMAKE_CROSSCOMPILING_EMULATOR
    "qemu-s390x;-L;/usr/s390x-linux-gnu;-cpu;max")

# Cross-compilation toolchain for 32-bit x86 (i686) Linux using the GNU
# toolchain.
#
# Usage:
#   cmake -S . -B build/cross-i686 \
#         -DCMAKE_TOOLCHAIN_FILE=cmake/toolchain-i686-linux-gnu.cmake \
#         -DCMAKE_BUILD_TYPE=Release
#
# Why this target exists: 32-bit `size_t` makes it the ABI in which
# size-arithmetic bugs of the form `(n + k) / d` actually wrap.  Round 531 found
# exactly that in `aead_aes_kwp_wrapped_len()` -- the same expression is correct
# on 64-bit `size_t` and the 64-bit test suite could never see it.
#
# This builds the portable tree plus the shared backends.  The x86 intrinsics
# kernels in src/x86 are compiled per-file with their own ISA flags; the
# baseline flags below deliberately request plain i686 so no SSE2 or later
# instruction can leak into a translation unit that is not compiled for it.
#
# Runtime: the dispatcher's CPU feature query works here, and a 32-bit process
# on a 64-bit kernel reports the host's CPUID bits.  The portable backend is the
# safe floor, and tests are executed through qemu-i386.

set(CMAKE_SYSTEM_NAME Linux)
set(CMAKE_SYSTEM_PROCESSOR i686)

set(AEAD_CROSS_PREFIX "i686-linux-gnu-" CACHE STRING
    "Cross toolchain prefix for 32-bit x86 Linux")

set(CMAKE_C_COMPILER   "${AEAD_CROSS_PREFIX}gcc")

# The i686 cross package on this host ships only the C compiler (there is no
# i686-linux-gnu-g++), so C++ is produced by the host g++ with -m32.  That is
# a real 32-bit target ABI -- verified by `file` reporting "ELF 32-bit LSB ...
# Intel 80386" -- so it exercises the same word-size-sensitive arithmetic as a
# native i686 build.  The C++ side of this tree is the header-only RAII wrapper
# (tests/cxx), which is where that ABI distinction matters least.
set(CMAKE_CXX_COMPILER "g++")

# Baseline: plain i686 (CMOV, FPU) with no x86-64 extensions.  -m32 is explicit
# because the host g++ defaults to the 64-bit ABI.
#
# The C++ include path needs the i686 sysroot added explicitly: the host g++
# -m32 run searches /usr/include/x86_64-linux-gnu/c++/13/32 for libstdc++
# headers, but then falls through to the 64-bit /usr/include for the C library
# headers, where <linux/errno.h> pulls in a missing 64-bit asm/errno.h.
set(CMAKE_C_FLAGS_INIT   "-march=i686 -m32")
set(CMAKE_CXX_FLAGS_INIT
    "-march=i686 -m32 -isystem /usr/i686-linux-gnu/include")

set(CMAKE_FIND_ROOT_PATH /usr/i686-linux-gnu)
set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_PACKAGE ONLY)

# Tests are executed natively when the host can run 32-bit executables, and
# through qemu-i386 otherwise.
#
# The original setting always used the emulator, which cost a 4x slowdown on a
# host that needs none: the same test_pubkey binary completes in 326 s native
# and exceeded the 1200 s registered budget under qemu-i386 (round 770).  An
# x86-64 Linux host with a 32-bit loader runs these ELF files directly; other
# hosts (and any host without /lib/ld-linux.so.2) still need the emulator, so
# the decision cannot be baked into the file.
#
# The probe compiles and runs a trivial -m32 program rather than testing for
# the loader alone: only an actual link-and-run proves this toolchain's output
# is executable here.
set(_i686_probe_src "${CMAKE_CURRENT_LIST_DIR}/../.opencode/tmp/i686_native_probe.c")
set(_i686_native_probe "${CMAKE_CURRENT_LIST_DIR}/../.opencode/tmp/i686_native_probe")
if(NOT DEFINED AEAD_I686_NATIVE)
    file(WRITE "${_i686_probe_src}" "int main(void){return 0;}\n")
    execute_process(
        COMMAND "${AEAD_CROSS_PREFIX}gcc" -march=i686 -m32 -o "${_i686_native_probe}" "${_i686_probe_src}"
        RESULT_VARIABLE _i686_cc_rc
        OUTPUT_QUIET ERROR_QUIET)
    if(_i686_cc_rc EQUAL 0)
        execute_process(
            COMMAND "${_i686_native_probe}"
            RESULT_VARIABLE _i686_run_rc
            OUTPUT_QUIET ERROR_QUIET)
        if(_i686_run_rc EQUAL 0)
            set(AEAD_I686_NATIVE TRUE CACHE INTERNAL "Host runs i686 binaries natively")
        else()
            set(AEAD_I686_NATIVE FALSE CACHE INTERNAL "Host cannot run i686 binaries")
        endif()
        file(REMOVE "${_i686_native_probe}")
    else()
        set(AEAD_I686_NATIVE FALSE CACHE INTERNAL "Host cannot run i686 binaries")
    endif()
    file(REMOVE "${_i686_probe_src}")
endif()

if(AEAD_I686_NATIVE)
    # No CMAKE_CROSSCOMPILING_EMULATOR: CTest runs the binaries directly, and
    # tests/CMakeLists.txt takes its non-cross-compiling path.
else()
    set(CMAKE_CROSSCOMPILING_EMULATOR
        "qemu-i386" CACHE STRING
        "Emulator used for cross-compiled tests")
endif()

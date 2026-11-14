cmake_minimum_required(VERSION 3.16)

# ---------------------------------------------------------------------------
# Harness library: static, dependency free.
# ---------------------------------------------------------------------------
add_library(aead_test_harness STATIC
    harness/runner.c
    harness/hexio.c
    harness/backend_log.c)

set_target_properties(aead_test_harness PROPERTIES
    C_STANDARD 99
    C_STANDARD_REQUIRED ON
    C_EXTENSIONS OFF)

target_include_directories(aead_test_harness PUBLIC
    "${CMAKE_CURRENT_SOURCE_DIR}/harness")

target_compile_options(aead_test_harness PRIVATE ${AEAD_C_WARNINGS})

if(AEAD_ARCH_X86_64)
    target_compile_definitions(aead_test_harness PUBLIC AEAD_ARCH_X86_64=1)
endif()
if(AEAD_ARCH_ARM64)
    target_compile_definitions(aead_test_harness PUBLIC AEAD_ARCH_ARM64=1)
endif()

# ---------------------------------------------------------------------------
# aead_add_test(<name> <source>...)
#
# Creates an executable named test_<name> linked against the library and the
# harness, and registers it with CTest. AEAD_FORCE_BACKEND is read by the
# harness at run time, so any value passed in the environment is forwarded to
# the library under test without extra CMake plumbing.
#
# AEAD_TEST_TIMEOUT_SECONDS may be set before calling to override the default
# 300 s budget.  It exists because SLH-DSA (FIPS-205) is intrinsically
# expensive: signing walks a hypertree of WOTS+ chains, so a suite that covers
# all twelve parameter sets at six message lengths legitimately needs several
# minutes.  Raising the budget for those targets is honest; shrinking the
# coverage to fit an arbitrary limit would not be.
# ---------------------------------------------------------------------------
function(aead_add_test name)
    set(_target "test_${name}")
    add_executable(${_target} ${ARGN})
    set_target_properties(${_target} PROPERTIES
        C_STANDARD 99
        C_STANDARD_REQUIRED ON
        C_EXTENSIONS OFF)
    # Threads::Threads is a no-op on platforms whose libc already has pthreads
    # and adds -lpthread where it is separate.  The thread-safety test needs it;
    # linking it for every test keeps a single code path (the flag is inert
    # where unused) and avoids a per-test special case.
    target_link_libraries(${_target} PRIVATE aead aead_test_harness
                          Threads::Threads)
    target_compile_options(${_target} PRIVATE ${AEAD_C_WARNINGS} ${AEAD_SANITIZE_FLAGS})
    target_link_options(${_target} PRIVATE ${AEAD_SANITIZE_FLAGS})

    add_test(NAME ${name} COMMAND ${_target})
    set(_timeout 300)
    if(DEFINED AEAD_TEST_TIMEOUT_SECONDS)
        set(_timeout ${AEAD_TEST_TIMEOUT_SECONDS})
    endif()
    set_tests_properties(${name} PROPERTIES
        LABELS "unit"
        TIMEOUT ${_timeout}
        FAIL_REGULAR_EXPRESSION "FAILED")

    if(NOT CMAKE_CROSSCOMPILING)
        # Nothing to do: CTest runs the binary natively.
    endif()
endfunction()

# ---------------------------------------------------------------------------
# Tests
# ---------------------------------------------------------------------------
add_subdirectory(smoke)
add_subdirectory(selftest)
add_subdirectory(soft)
add_subdirectory(pq)
add_subdirectory(modes)
add_subdirectory(aead)
add_subdirectory(api)
add_subdirectory(arm)
add_subdirectory(x86)
add_subdirectory(sp4)
add_subdirectory(digest)
add_subdirectory(pubkey)

# C++11 wrapper check. Only meaningful when a C++ compiler is available; the
# root project always enables CXX, so this is unconditional.
add_subdirectory(cxx)

# L3.3 raw socket layer (epoll+ET / IOCP), only when AEAD_BUILD_ASIO=ON.
if(AEAD_BUILD_ASIO)
    add_subdirectory(net)
endif()

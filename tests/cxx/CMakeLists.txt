# C++ wrapper: functional tests, throwing-mode tests and the overhead benchmark.
#
# The wrapper is header-only, so every target here compiles the header itself.
# test_cxx_throw.cpp defines AEAD_CPP_THROW in its own translation unit (via the
# source, not a target-wide flag) so the throwing path is exercised for real
# while the other tests keep the status-returning path.
add_executable(test_cxx_wrapper test_cxx_wrapper.cpp)

set_target_properties(test_cxx_wrapper PROPERTIES
    CXX_STANDARD 11
    CXX_STANDARD_REQUIRED ON
    CXX_EXTENSIONS OFF)

target_link_libraries(test_cxx_wrapper PRIVATE aead_cxx aead_test_harness)
target_compile_options(test_cxx_wrapper PRIVATE
    ${AEAD_CXX_WARNINGS} ${AEAD_SANITIZE_FLAGS})
target_link_options(test_cxx_wrapper PRIVATE ${AEAD_SANITIZE_FLAGS})

add_test(NAME cxx_wrapper COMMAND test_cxx_wrapper)
set_tests_properties(cxx_wrapper PROPERTIES
    LABELS "unit"
    TIMEOUT 300
    FAIL_REGULAR_EXPRESSION "FAILED")

add_executable(test_cxx_throw test_cxx_throw.cpp)

set_target_properties(test_cxx_throw PROPERTIES
    CXX_STANDARD 11
    CXX_STANDARD_REQUIRED ON
    CXX_EXTENSIONS OFF)

target_link_libraries(test_cxx_throw PRIVATE aead_cxx aead_test_harness)
target_compile_options(test_cxx_throw PRIVATE
    ${AEAD_CXX_WARNINGS} ${AEAD_SANITIZE_FLAGS})
target_link_options(test_cxx_throw PRIVATE ${AEAD_SANITIZE_FLAGS})

add_test(NAME cxx_throw COMMAND test_cxx_throw)
set_tests_properties(cxx_throw PROPERTIES
    LABELS "unit"
    TIMEOUT 300
    FAIL_REGULAR_EXPRESSION "FAILED")

# The overhead benchmark is not a CTest test: it takes seconds and its numbers
# are only meaningful on an idle machine.  scripts/check-cxx-overhead.sh runs
# it and asserts the 2% threshold.
# ---------------------------------------------------------------------------
# L3: Boost.Asio TLS integration interop tests (only when AEAD_BUILD_ASIO=ON).
#
# The stream itself is header-only; this target compiles the header and drives
# it against the real OpenSSL TLS 1.3 stack through boost::asio::ssl::stream.
# ---------------------------------------------------------------------------
if(AEAD_BUILD_ASIO)
    find_package(OpenSSL REQUIRED)

    add_executable(test_tls_asio test_tls_asio.cpp)
    set_target_properties(test_tls_asio PROPERTIES
        CXX_STANDARD 11
        CXX_STANDARD_REQUIRED ON
        CXX_EXTENSIONS OFF)
    target_include_directories(test_tls_asio PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
    target_link_libraries(test_tls_asio PRIVATE aead aead_test_harness
                          OpenSSL::SSL OpenSSL::Crypto Threads::Threads)
    if(WIN32)
        target_link_libraries(test_tls_asio PRIVATE ws2_32 mswsock)
    endif()
    target_compile_options(test_tls_asio PRIVATE
        ${AEAD_CXX_WARNINGS} ${AEAD_SANITIZE_FLAGS})
    target_link_options(test_tls_asio PRIVATE ${AEAD_SANITIZE_FLAGS})

    add_test(NAME tls_asio COMMAND test_tls_asio)
    set_tests_properties(tls_asio PROPERTIES
        LABELS "unit"
        TIMEOUT 300
        FAIL_REGULAR_EXPRESSION "FAILED")
endif()

add_executable(bench_cxx_overhead bench_cxx_overhead.cpp)

set_target_properties(bench_cxx_overhead PROPERTIES
    CXX_STANDARD 11
    CXX_STANDARD_REQUIRED ON
    CXX_EXTENSIONS OFF)

target_link_libraries(bench_cxx_overhead PRIVATE aead_cxx)
target_compile_options(bench_cxx_overhead PRIVATE ${AEAD_CXX_WARNINGS} ${AEAD_SANITIZE_FLAGS})
target_link_options(bench_cxx_overhead PRIVATE ${AEAD_SANITIZE_FLAGS})

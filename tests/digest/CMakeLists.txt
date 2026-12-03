# Generic digest layer (include/aead/aead_digest.h): KATs, streaming invariance,
# XOF contract, API contract and the OpenSSL differential test.
#
# The differential test is TEST-ONLY and links the host libcrypto; it is built
# only when CMake finds OpenSSL, so the default build has no new dependency.
aead_add_test(digest_kat      test_digest_kat.c)
aead_add_test(digest_segment  test_digest_segment.c)
# BLAKE2s bulk-path equivalence: the T91 rewrite added a bulk kernel and routed
# update() through it (mirroring BLAKE2b), which introduced a second
# implementation of the counter/bookkeeping.  test_digest_segment covers all
# algorithms but only up to 4 KiB; this covers 0..200000 bytes with block-edge
# lengths, single-chunk bulk calls and awkward fragmentation patterns.
aead_add_test(digest_blake2s_bulk test_blake2s_bulk.c)
aead_add_test(digest_xof      test_digest_xof.c)

# BLAKE2b AVX2 bulk-kernel equivalence vs the portable single-block kernel
# (byte-identical chaining values for 4 independent messages).  x86_64 only:
# the kernel symbol exists only in src/x86 and only under -mavx2; non-x86
# builds cannot link it and skip the entry.  The test body also skips when the
# host CPU lacks AVX2.
if(AEAD_ARCH_X86_64)
    aead_add_test(digest_blake2b_avx2_bulk test_blake2b_avx2_bulk.c)
    target_include_directories(test_digest_blake2b_avx2_bulk PRIVATE
        "${CMAKE_SOURCE_DIR}/src/core" "${CMAKE_SOURCE_DIR}/tests"
        "${CMAKE_SOURCE_DIR}/src/x86" "${CMAKE_SOURCE_DIR}/include")
endif()
aead_add_test(digest_api      test_digest_api.c)
aead_add_test(digest_dispatch test_digest_dispatch.c)
aead_add_test(digest_block_parity test_digest_block_parity.c)

# Cross-tier parity: the dispatcher picks an accelerated tier from CPU bits, so
# a single binary only ever exercises one of them.  One ctest entry per
# backend makes the tier explicit and asserts each accelerated tier against the
# portable kernels.  "soft" is included so the matrix is complete and so a
# regression that makes an override silently ineffective is visible.
# The tier list is per-architecture.  The x86 names (shani/avx2/avx512) name
# kernels that exist only in src/x86, so registering them on an ARM build would
# make the entry request a tier the binary cannot honour; the dispatcher then
# degrades to the best safe kernel and the entry stops testing the ARMCE tier.
# soft is always present; each architecture contributes its own names.  The
# names were derived from aead_digest_impl_name() / aead_digest_impl_supported(),
# not guessed.
set(_digest_tiers soft)
if(AEAD_ARCH_X86_64)
    list(APPEND _digest_tiers shani avx2 avx512 blake2b-avx2)
elseif(AEAD_ARCH_ARM64 OR AEAD_ARCH_ARM32)
    list(APPEND _digest_tiers armce)
endif()
foreach(_tier ${_digest_tiers})
    aead_add_test(digest_tier_parity_${_tier} test_digest_tier_parity.c)
    set_tests_properties("digest_tier_parity_${_tier}" PROPERTIES
        ENVIRONMENT "AEAD_DIGEST_BACKEND=${_tier}")
endforeach()
aead_add_test(digest_sm3 test_digest_sm3.c)
aead_add_test(digest_sm3_batch test_digest_sm3_batch.c)
aead_add_test(digest_ascon test_digest_ascon.c)

target_include_directories(test_digest_kat PRIVATE
    "${CMAKE_SOURCE_DIR}/src/core" "${CMAKE_SOURCE_DIR}/tests")
target_include_directories(test_digest_segment PRIVATE
    "${CMAKE_SOURCE_DIR}/src/core" "${CMAKE_SOURCE_DIR}/tests")
target_include_directories(test_digest_xof PRIVATE
    "${CMAKE_SOURCE_DIR}/src/core" "${CMAKE_SOURCE_DIR}/tests")
target_include_directories(test_digest_api PRIVATE
    "${CMAKE_SOURCE_DIR}/src/core" "${CMAKE_SOURCE_DIR}/tests")
target_include_directories(test_digest_dispatch PRIVATE
    "${CMAKE_SOURCE_DIR}/src/core" "${CMAKE_SOURCE_DIR}/tests")
target_include_directories(test_digest_block_parity PRIVATE
    "${CMAKE_SOURCE_DIR}/src/core" "${CMAKE_SOURCE_DIR}/tests")
target_include_directories(test_digest_sm3 PRIVATE
    "${CMAKE_SOURCE_DIR}/src/core" "${CMAKE_SOURCE_DIR}/tests")
target_include_directories(test_digest_sm3_batch PRIVATE
    "${CMAKE_SOURCE_DIR}/src/core" "${CMAKE_SOURCE_DIR}/tests")
target_include_directories(test_digest_ascon PRIVATE
    "${CMAKE_SOURCE_DIR}/src/core" "${CMAKE_SOURCE_DIR}/tests")

find_package(OpenSSL QUIET)
if(OpenSSL_FOUND AND NOT CMAKE_CROSSCOMPILING)
    aead_add_test(digest_openssl test_digest_openssl.c)
    target_include_directories(test_digest_openssl PRIVATE
        "${CMAKE_SOURCE_DIR}/src/core" "${CMAKE_SOURCE_DIR}/tests")
    target_link_libraries(test_digest_openssl PRIVATE OpenSSL::Crypto)
    # The differential test deliberately exercises 100000-byte messages many
    # times over 16 algorithms; give it a larger budget than the unit tests.
    set_tests_properties(digest_openssl PROPERTIES TIMEOUT 600)

    aead_add_test(digest_sm3_openssl test_digest_sm3_openssl.c)
    target_include_directories(test_digest_sm3_openssl PRIVATE
        "${CMAKE_SOURCE_DIR}/src/core" "${CMAKE_SOURCE_DIR}/tests")
    target_link_libraries(test_digest_sm3_openssl PRIVATE OpenSSL::Crypto)
    # 200 random messages up to 1 MiB plus the 0..300 sweep; the sweep alone is
    # 301 fresh hashes of both implementations.
    set_tests_properties(digest_sm3_openssl PROPERTIES TIMEOUT 600)

    aead_add_test(digest_sm3_batch_openssl test_digest_sm3_batch_openssl.c)
    target_include_directories(test_digest_sm3_batch_openssl PRIVATE
        "${CMAKE_SOURCE_DIR}/src/core" "${CMAKE_SOURCE_DIR}/tests")
    target_link_libraries(test_digest_sm3_batch_openssl PRIVATE OpenSSL::Crypto)
    set_tests_properties(digest_sm3_batch_openssl PROPERTIES TIMEOUT 600)
else()
    message(STATUS "aead: OpenSSL not found, digest differential test skipped")
endif()

# Benchmark: TSC cycles/byte for every algorithm, interleaved against OpenSSL.
if(OpenSSL_FOUND AND NOT CMAKE_CROSSCOMPILING)
    add_executable(bench_digest bench_digest.c)
    set_target_properties(bench_digest PROPERTIES
        C_STANDARD 99
        C_STANDARD_REQUIRED ON
        C_EXTENSIONS OFF)
    target_link_libraries(bench_digest PRIVATE aead OpenSSL::Crypto)
    target_compile_options(bench_digest PRIVATE ${AEAD_C_WARNINGS} ${AEAD_SANITIZE_FLAGS})
    target_link_options(bench_digest PRIVATE ${AEAD_SANITIZE_FLAGS})
    target_include_directories(bench_digest PRIVATE
        "${CMAKE_SOURCE_DIR}/src/core" "${CMAKE_SOURCE_DIR}/tests/harness")
endif()

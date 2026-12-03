# AArch64 backend tests (src/arm): AES CE, PMULL GHASH and SM4E.
#
# Only built when the target really is AArch64; src/arm is compiled only under
# AEAD_ARCH_ARM64, so on any other target these symbols do not exist.
# AArch64 and AArch32 share the src/arm backend tree (AEAD_ARCH_ARM64 is the
# compile definition for "the src/arm tree is present", set for both by the root
# CMakeLists), so the same tests run on both ABIs.
if(AEAD_ARCH_ARM64 OR AEAD_ARCH_ARM32)
    aead_add_test(arm_backend test_arm_backend.c)
    aead_add_test(arm_kat_diff test_arm_kat_diff.c)
    aead_add_test(arm_neon_blocks test_arm_neon_blocks.c)
    # Digest tier selection on ARM: SHA1/224/256 gate on HWCAP_SHA2,
    # SHA384/512 on HWCAP_SHA512.  A core with SHA2 but no SHA512 must keep the
    # 512 family on the portable path; that fallback was only checked by hand
    # (cortex-a53) before this file existed.
    aead_add_test(arm_digest_tiers test_arm_digest_tiers.c)

    # The no-SHA512 branch only exists on a core without FEAT_SHA512, so the
    # default entry (qemu -cpu max) skips it.  A second entry pins a CPU that
    # has SHA2 but not SHA512 (cortex-a53) so the portable fallback is executed
    # in CI instead of being asserted only by hand.
    if(AEAD_ARCH_ARM64 AND NOT AEAD_ARCH_ARM32)
        add_test(NAME arm_digest_tiers_no_sha512
                 COMMAND test_arm_digest_tiers)
        set_tests_properties(arm_digest_tiers_no_sha512 PROPERTIES
            ENVIRONMENT "QEMU_CPU=cortex-a53"
            LABELS "unit"
            TIMEOUT 300
            FAIL_REGULAR_EXPRESSION "FAILED")
    endif()

    foreach(_t test_arm_backend test_arm_kat_diff test_arm_neon_blocks
               test_arm_digest_tiers)
        target_include_directories(${_t} PRIVATE
            "${CMAKE_SOURCE_DIR}/src/core"
            "${CMAKE_SOURCE_DIR}/src/arm"
            "${CMAKE_SOURCE_DIR}/tests")
    endforeach()

    # Cycles/byte for the NEON kernels.  Not registered with CTest: it takes
    # seconds and its numbers are only meaningful on an idle machine.
    add_executable(bench_arm_neon bench_arm_neon.c)
    set_target_properties(bench_arm_neon PROPERTIES
        C_STANDARD 99
        C_STANDARD_REQUIRED ON
        C_EXTENSIONS OFF)
    target_link_libraries(bench_arm_neon PRIVATE aead)
    target_compile_options(bench_arm_neon PRIVATE ${AEAD_C_WARNINGS})
    target_include_directories(bench_arm_neon PRIVATE
        "${CMAKE_SOURCE_DIR}/src/core"
        "${CMAKE_SOURCE_DIR}/src/arm"
        "${CMAKE_SOURCE_DIR}/tests")

    # SVE2 SHA-256 (recovered): kernel KAT + NEON parity + the HWCAP2 gate.
    # AArch32 has no SVE2 at all, so the file is AArch64-only.
    if(AEAD_ARCH_ARM64 AND NOT AEAD_ARCH_ARM32)
        aead_add_test(arm_sve2_sha256 test_arm_sve2_sha256.c)
        target_include_directories(test_arm_sve2_sha256 PRIVATE
            "${CMAKE_SOURCE_DIR}/src/core"
            "${CMAKE_SOURCE_DIR}/src/arm"
            "${CMAKE_SOURCE_DIR}/tests")
        add_test(NAME arm_sve2_sha256_force_sve
                 COMMAND test_arm_sve2_sha256)
        set_tests_properties(arm_sve2_sha256_force_sve PROPERTIES
            ENVIRONMENT "AEAD_SVE2_TEST_REQUIRE=1"
            LABELS "unit"
            TIMEOUT 300
            FAIL_REGULAR_EXPRESSION "FAILED")
        add_test(NAME arm_sve2_sha256_no_sve_cpu
                 COMMAND test_arm_sve2_sha256)
        set_tests_properties(arm_sve2_sha256_no_sve_cpu PROPERTIES
            ENVIRONMENT "QEMU_CPU=cortex-a53"
            LABELS "unit"
            TIMEOUT 300
            FAIL_REGULAR_EXPRESSION "FAILED")
        add_test(NAME arm_sve2_sha256_gate_closed
                 COMMAND test_arm_sve2_sha256)
        set_tests_properties(arm_sve2_sha256_gate_closed PROPERTIES
            ENVIRONMENT "AEAD_SVE2_TEST_HIDE=1"
            LABELS "unit"
            TIMEOUT 300
            FAIL_REGULAR_EXPRESSION "FAILED")

        # ChaCha20 scalar reference in the same TU (sve2_kernels.c).  It has no
        # dispatch slot by design, so this file pins the RFC 8439 vector and
        # NEON parity only.
        aead_add_test(arm_sve2_chacha20 test_arm_sve2_chacha20.c)
        target_include_directories(test_arm_sve2_chacha20 PRIVATE
            "${CMAKE_SOURCE_DIR}/src/core"
            "${CMAKE_SOURCE_DIR}/src/arm"
            "${CMAKE_SOURCE_DIR}/tests")
        add_test(NAME arm_sve2_chacha20_hidden_gate
                 COMMAND test_arm_sve2_chacha20)
        set_tests_properties(arm_sve2_chacha20_hidden_gate PROPERTIES
            ENVIRONMENT "AEAD_SVE2_TEST_HIDE=1"
            LABELS "unit"
            TIMEOUT 300
            FAIL_REGULAR_EXPRESSION "FAILED")
    endif()
endif()

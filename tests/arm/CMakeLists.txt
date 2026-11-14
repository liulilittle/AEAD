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

    foreach(_t test_arm_backend test_arm_kat_diff test_arm_neon_blocks)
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
    endif()
endif()

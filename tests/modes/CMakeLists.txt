# Mode layer tests (src/modes): key setup, streaming ECB/CBC/CFB128/OFB/CTR,
# the one-shot wrappers, PKCS#7 and the CTR counter domain.
aead_add_test(modes_modes test_modes.c)

target_include_directories(test_modes_modes PRIVATE
    "${CMAKE_SOURCE_DIR}/tests"
    "${CMAKE_CURRENT_SOURCE_DIR}")

# TLS cipher-suite registry + record-layer vectors (RFC 9846/5288/7905/5246/6101).
aead_add_test(tls_record test_tls_record.c)

target_include_directories(test_tls_record PRIVATE
    "${CMAKE_SOURCE_DIR}/tests"
    "${CMAKE_CURRENT_SOURCE_DIR}")
# Constant-time claims measured with a Welch t-test (process T96).  The
# negative control inside the file must trip or the measurements prove nothing.
#
# RESOURCE_LOCK serialises this test against other timing-sensitive tests.  A
# statistical timing measurement assumes the machine is otherwise quiet; under
# ctest -j 8 a concurrent CPU-bound test raises the noise floor and produced
# one intermittent failure during development.  The test is cheap (a few
# seconds), so serialising it costs nothing and removes a source of flakiness
# that would otherwise be indistinguishable from a real leak.
aead_add_test(constant_time test_constant_time.c)
set_tests_properties(constant_time PROPERTIES RESOURCE_LOCK timing_measurements)

# Per-backend proof that the PUBLIC ECB/CBC entry points execute the accelerated
# kernels of the latched backend.  One ctest entry per force name; the test
# asserts the FIPS-197 / SP 800-38A vectors through aead_mode_oneshot().  A
# table wired to the portable kernel would still pass the ops-slot comparison
# in tests/x86/test_x86_backend.c, so the public path needs its own gate.
# AEAD_FORCE_BACKEND is only read in test builds, which is where these entries
# are registered.
#
# The list is per-architecture: forcing "aesni" on an AArch64 build is refused
# (that table is not compiled there), so registering the x86 names would make
# the suite red for a reason that has nothing to do with the kernels under
# test.  SOFT is always present; each architecture contributes its own
# accelerated names.  The names were derived by probing each build's
# aead_backend_compiled()/available() (w543_run.sh), not guessed.
set(_block_tiers soft)
if(AEAD_ARCH_X86_64)
    list(APPEND _block_tiers aesni avx2 vaes avx512 gfni)
elseif(AEAD_ARCH_ARM64 OR AEAD_ARCH_ARM32)
    list(APPEND _block_tiers arm-ce)
elseif(AEAD_ARCH_RISCV64)
    list(APPEND _block_tiers riscv64)
elseif(AEAD_ARCH_MIPS64)
    list(APPEND _block_tiers mips64)
elseif(AEAD_ARCH_S390X)
    list(APPEND _block_tiers s390x)
elseif(AEAD_ARCH_PPC64LE)
    list(APPEND _block_tiers ppc64le)
endif()
foreach(_tier ${_block_tiers})
    aead_add_test(block_tiers_${_tier} test_block_tiers.c)
    target_include_directories(test_block_tiers_${_tier} PRIVATE
        "${CMAKE_SOURCE_DIR}/tests"
        "${CMAKE_CURRENT_SOURCE_DIR}")
    set_tests_properties("block_tiers_${_tier}" PROPERTIES
        ENVIRONMENT "AEAD_FORCE_BACKEND=${_tier}")
endforeach()

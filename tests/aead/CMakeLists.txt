# AEAD constructions (src/aead): GCM, CCM, EAX, OCB, SIV, GCM-SIV,
# ChaCha20-Poly1305 / XChaCha20-Poly1305 and the runtime dispatcher.
aead_add_test(aead_gcm test_aead_gcm.c)
aead_add_test(aead_ccm test_aead_ccm.c)
aead_add_test(aead_ccp test_aead_ccp.c)
aead_add_test(aead_eax test_aead_eax.c)
aead_add_test(aead_ocb test_aead_ocb.c)
aead_add_test(aead_siv test_aead_siv.c)
aead_add_test(aead_gcm_siv test_aead_gcm_siv.c)
aead_add_test(aead_any test_aead_any.c)
# Backend parity: the same AEAD inputs must give the same bytes on every
# accelerated backend and on the portable one.  The other AEAD tests build keys
# with test_key_fixture.h, which pins AEAD_BACKEND_SOFT, so this is the only
# test that reaches the mode layer on an accelerated backend.
aead_add_test(aead_backend_parity test_aead_backend_parity.c)
# AEGIS (RFC 10032), XAES-256-GCM (C2SP) and Ascon-AEAD128 (SP 800-232).
aead_add_test(aead_extra test_aead_extra.c)
# Fragmentation consistency: a streaming AEAD must produce the same bytes no
# matter how the caller chops the input.  Guards the class of defect where a
# bulk bypass ignores withheld output state (discover D-2026-10-22-101).
aead_add_test(aead_fragment_consistency test_aead_fragment_consistency.c)

# The tests build their own aead_key with tests/aead/test_key_fixture.h because
# aead_key_init() lives in src/core/aead_key.c and is owned by another change.
target_include_directories(test_aead_gcm PRIVATE
    "${CMAKE_SOURCE_DIR}/src/core"
    "${CMAKE_SOURCE_DIR}/src/aead"
    "${CMAKE_SOURCE_DIR}/tests"
    "${CMAKE_SOURCE_DIR}/tests/aead")
target_include_directories(test_aead_ccm PRIVATE
    "${CMAKE_SOURCE_DIR}/src/core"
    "${CMAKE_SOURCE_DIR}/src/aead"
    "${CMAKE_SOURCE_DIR}/tests"
    "${CMAKE_SOURCE_DIR}/tests/aead")
target_include_directories(test_aead_ccp PRIVATE
    "${CMAKE_SOURCE_DIR}/src/core"
    "${CMAKE_SOURCE_DIR}/src/aead"
    "${CMAKE_SOURCE_DIR}/tests"
    "${CMAKE_SOURCE_DIR}/tests/aead")
target_include_directories(test_aead_eax PRIVATE
    "${CMAKE_SOURCE_DIR}/src/core"
    "${CMAKE_SOURCE_DIR}/src/aead"
    "${CMAKE_SOURCE_DIR}/tests"
    "${CMAKE_SOURCE_DIR}/tests/aead")
target_include_directories(test_aead_ocb PRIVATE
    "${CMAKE_SOURCE_DIR}/src/core"
    "${CMAKE_SOURCE_DIR}/src/aead"
    "${CMAKE_SOURCE_DIR}/tests"
    "${CMAKE_SOURCE_DIR}/tests/aead")
target_include_directories(test_aead_siv PRIVATE
    "${CMAKE_SOURCE_DIR}/src/core"
    "${CMAKE_SOURCE_DIR}/src/aead"
    "${CMAKE_SOURCE_DIR}/tests"
    "${CMAKE_SOURCE_DIR}/tests/aead")
target_include_directories(test_aead_gcm_siv PRIVATE
    "${CMAKE_SOURCE_DIR}/src/core"
    "${CMAKE_SOURCE_DIR}/src/aead"
    "${CMAKE_SOURCE_DIR}/tests"
    "${CMAKE_SOURCE_DIR}/tests/aead")
target_include_directories(test_aead_any PRIVATE
    "${CMAKE_SOURCE_DIR}/src/core"
    "${CMAKE_SOURCE_DIR}/src/aead"
    "${CMAKE_SOURCE_DIR}/tests"
    "${CMAKE_SOURCE_DIR}/tests/aead")
target_include_directories(test_aead_extra PRIVATE
    "${CMAKE_SOURCE_DIR}/src/core"
    "${CMAKE_SOURCE_DIR}/src/aead"
    "${CMAKE_SOURCE_DIR}/tests"
    "${CMAKE_SOURCE_DIR}/tests/aead")
target_include_directories(test_aead_backend_parity PRIVATE
    "${CMAKE_SOURCE_DIR}/src/core"
    "${CMAKE_SOURCE_DIR}/src/aead"
    "${CMAKE_SOURCE_DIR}/tests"
    "${CMAKE_SOURCE_DIR}/tests/aead")
target_include_directories(test_aead_fragment_consistency PRIVATE
    "${CMAKE_SOURCE_DIR}/src/core"
    "${CMAKE_SOURCE_DIR}/src/aead"
    "${CMAKE_SOURCE_DIR}/tests"
    "${CMAKE_SOURCE_DIR}/tests/aead")

# Backend reachability: a backend that is compiled and supported by the CPU must
# be reported available, and a forced selection must be honoured or refused --
# never silently replaced.  Guards the class of defect where a capability query
# is compiled out by a build rule that misses its filename (discover
# D-2026-10-23-142: the ARM32 SHA CE kernels were unreachable and every test
# still passed).
aead_add_test(backend_reachability test_backend_reachability.c)
target_include_directories(test_backend_reachability PRIVATE
    "${CMAKE_SOURCE_DIR}/src/core"
    "${CMAKE_SOURCE_DIR}/tests"
    "${CMAKE_SOURCE_DIR}/tests/harness")

# aead_add_test() installs the test with no ENVIRONMENT property, so ctest ran
# only the "variable absent" branch of the AEAD_FORCE_BACKEND contract.  Every
# other branch -- accept, refuse, and the "auto" no-op -- was reachable only by
# hand.  There are four outcomes and each gets its own ctest entry so a
# regression in any one of them fails the suite instead of hiding behind the
# unset case.  The names are test-build only (AEAD_CPU_READ_ENV requires
# AEAD_TESTING or AEAD_ALLOW_ENV_BACKEND), so this adds no product surface.
# "arm-ce" and "aesni" are both valid names, but no build contains both
# tables (AESNI..GFNI are x86-64 only, NEON is AArch64 only).  Injecting both
# therefore exercises the "parses fine, but this build has no table for it"
# rejection on every target: the absent one must be refused with exactly
# AEAD_ERR_BACKEND_UNAVAILABLE, while the present one must be accepted or
# refused according to the CPU.  That branch is distinct from the unparseable
# name case above -- a broken aead_cpu_apply_env() could refuse garbage and
# still silently accept a valid name whose table is missing.
foreach(_env_case "soft" "auto" "not-a-backend-name" "arm-ce" "aesni")
    aead_add_test(backend_reachability_env_${_env_case}
                  test_backend_reachability.c)
    target_include_directories(test_backend_reachability_env_${_env_case} PRIVATE
        "${CMAKE_SOURCE_DIR}/src/core"
        "${CMAKE_SOURCE_DIR}/tests"
        "${CMAKE_SOURCE_DIR}/tests/harness")
    set_tests_properties("backend_reachability_env_${_env_case}" PROPERTIES
        ENVIRONMENT "AEAD_FORCE_BACKEND=${_env_case}")
endforeach()
aead_add_test(aead_thread_safety test_thread_safety.c)
aead_add_test(aead_failure_hygiene test_aead_failure_hygiene.c)

# Byte-exact differential test against OpenSSL (test_aead_diff.c).  TEST-ONLY:
# the library has no OpenSSL dependency; this binary links libcrypto and is
# built only when CMake finds OpenSSL, so the default build has no new
# dependency.  Cross builds skip it (libcrypto is the host library).
# RSA and DSA shipped with no test reference at all: a scan of every
# AEAD_API declaration in include/aead/ found 47 of them in aead_pubkey.h
# never mentioned under tests/, while both kernels are compiled into
# libaead.a.  This entry covers the sign/verify round trips end to end.
#
# Timeout: on the 32-bit ARM cross build under qemu-arm the three keygen
# cases take 3.8 s + 7.0 s + 23.4 s and the whole suite measures 367 s,
# against the default 300 s.  That is an emulator cost, not a product one;
# raising the budget here is the same choice already made for pq_slhdsa
# (tests/pq/CMakeLists.txt:28).
# Round 551: an ASan-instrumented Debug tree (wsl-debug-native-san) measured
# the suite past 900 s; the budget is raised to 2700 s so a slow build is not
# reported as a product failure.
#
# Round 552/552b: the budget was raised to 4200 s and then 5400 s.  Both
# raises cited the SLH-DSA suite's cost, not this one's -- the only evidence
# offered was that pubkey "shares the same instrumented-build cost profile".
# That is cross-metric extrapolation, not a measurement of pubkey.
#
# Round 554: measured with no timeout wall, directly on the binary:
#   msvc-asan (Debug + ASan)          31/31 passed, 735.87 s
#   wsl-debug-native-san (ASan+UBSan) 31/31 passed, 402.75 s
#   i686-check (round 533)            passed, 653.84 s
#   wsl-o0-constant-time              365.68 s (CTestCostData)
# so 735.87 s is the measured worst case.  The budget is set to 1200 s
# (+63% over that worst case), which is the smallest round figure that keeps
# the same discipline as pq_slhdsa: above the measured cost, with a real
# margin, and no longer 7.3x above it on another test's evidence.
set(AEAD_TEST_TIMEOUT_SECONDS 1200)
aead_add_test(pubkey test_pubkey.c)
unset(AEAD_TEST_TIMEOUT_SECONDS)
# The PEM sizing helpers live in src/core/bn_internal.h; the pubkey test drives
# aead_pem_body() directly so its own size arithmetic is load-bearing rather
# than masked by pem_encode()'s buffer.
target_include_directories(test_pubkey PRIVATE
    "${CMAKE_SOURCE_DIR}/src/core")

# AES Key Wrap (RFC 3394) and Key Wrap with Padding (RFC 5649).  The same
# AEAD_API scan that motivated test_pubkey.c found the six aead_keywrap.h
# functions with no test reference anywhere under tests/.  Oracles are the
# RFC 3394 section 4.1-4.6 and RFC 5649 section 6 published vectors plus the
# documented argument/buffer contract; a self-round-trip alone would stay
# green with the IV, the round count or the counter XOR all wrong.
aead_add_test(keywrap test_keywrap.c)

# 15 single-purpose public helpers that the AEAD_API scan found with no test
# reference: the aead_tls.h NULL-safe predicates, the two handshake accessors,
# the ECB/CBC one-shot wrappers, the CCM streaming decrypt entry points, ECDSA
# over a precomputed digest, and RC4-drop-n init/clear.  Oracles are NIST
# SP 800-38A F.1.1/F.2.1, the published RC4 vectors and the IANA registry
# values, not the library's own output.
aead_add_test(small_api test_small_api.c)

find_package(OpenSSL QUIET)
if(OpenSSL_FOUND AND NOT CMAKE_CROSSCOMPILING)
    aead_add_test(aead_diff test_aead_diff.c)
    target_include_directories(test_aead_diff PRIVATE
        "${CMAKE_SOURCE_DIR}/src/core"
        "${CMAKE_SOURCE_DIR}/src/aead"
        "${CMAKE_SOURCE_DIR}/tests"
        "${CMAKE_SOURCE_DIR}/tests/aead")
    target_link_libraries(test_aead_diff PRIVATE OpenSSL::Crypto)
    # 1000+ random cases per mode with lengths up to 65536; keep the timeout
    # generous so slow CI hosts do not flake.
    set_tests_properties(aead_diff PROPERTIES TIMEOUT 600)
else()
    message(STATUS "aead: OpenSSL not found, AEAD differential test skipped")
endif()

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
aead_add_test(aead_thread_safety test_thread_safety.c)
aead_add_test(aead_failure_hygiene test_aead_failure_hygiene.c)

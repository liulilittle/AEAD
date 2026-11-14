# Public-API completion tests (Phase 5): version/ABI/registry, block
# primitives, ChaCha20, Poly1305, CMAC/GHASH/POLYVAL, XTS and the SIV key.
#
# AEAD_ENABLE_TEST_HOOKS makes aead_cpu.h declare aead_backend_use_counts() and
# aead_backend_force_poison(); the library defines them unconditionally (see
# src/api/CONTRACT_NOTES.md item 1) and arms the poison backend only in a test
# build (AEAD_TESTING, which the root CMakeLists sets when tests are on).
aead_add_test(api_core  test_api_core.c)
aead_add_test(api_block test_api_block.c)
aead_add_test(api_chacha20 test_api_chacha20.c)
aead_add_test(api_poly1305 test_api_poly1305.c)
aead_add_test(api_mac    test_api_mac.c)
aead_add_test(api_xts    test_api_xts.c)
aead_add_test(api_xts_backend_parity test_xts_backend_parity.c)
aead_add_test(api_sivkey test_api_sivkey.c)

target_include_directories(test_api_core PRIVATE
    "${CMAKE_SOURCE_DIR}/tests")
target_include_directories(test_api_block PRIVATE
    "${CMAKE_SOURCE_DIR}/tests")
target_include_directories(test_api_chacha20 PRIVATE
    "${CMAKE_SOURCE_DIR}/tests")
target_include_directories(test_api_poly1305 PRIVATE
    "${CMAKE_SOURCE_DIR}/tests")
target_include_directories(test_api_mac PRIVATE
    "${CMAKE_SOURCE_DIR}/tests")
target_include_directories(test_api_xts PRIVATE
    "${CMAKE_SOURCE_DIR}/tests"
    "${CMAKE_CURRENT_SOURCE_DIR}")

target_compile_definitions(test_api_core PRIVATE AEAD_ENABLE_TEST_HOOKS=1)
target_include_directories(test_api_sivkey PRIVATE
    ${CMAKE_SOURCE_DIR}/tests)

# Generic HMAC / HKDF / TLS PRF / TLS 1.3 key schedule (include/aead/aead_kdf.h).
# KATs only: RFC 4231, RFC 5869, RFC 8448 and OpenSSL-generated PRF vectors,
# so the binary links no libcrypto and the s390x gate builds it unchanged.
aead_add_test(api_kdf_tls test_kdf_tls.c)

# SP5: TLS handshake state machine, Finished/verify_data, exporters and the
# TLS 1.2 key schedule.  Self-contained KATs (RFC 8448 + OpenSSL-baked), so it
# links no libcrypto and the s390x gate builds it unchanged.
aead_add_test(api_tls_sp5 test_tls_sp5.c)
target_include_directories(test_api_tls_sp5 PRIVATE
    "${CMAKE_SOURCE_DIR}/tests/api")

# SP5a: L2 handshake state machine (transport independent, Asio-ready).
aead_add_test(api_tls_handshake test_tls_handshake.c)
target_include_directories(test_api_tls_handshake PRIVATE
    "${CMAKE_SOURCE_DIR}/tests/api")

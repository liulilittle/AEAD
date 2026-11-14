# Portable core (soft) primitives: AES, SM4, Camellia, ChaCha20, Poly1305,
# GHASH/POLYVAL, CMAC (AES and SM4) and SHA-256/HMAC/HKDF, plus the shared core
# helpers.
aead_add_test(soft_aes     test_aes_soft.c)
aead_add_test(soft_sm4     test_sm4_soft.c)
aead_add_test(camellia     test_camellia.c)
aead_add_test(soft_cmac    test_cmac_soft.c)
aead_add_test(soft_chacha  test_chacha_soft.c)
aead_add_test(soft_ghash   test_ghash_soft.c)
aead_add_test(soft_sha256  test_sha256_soft.c)
aead_add_test(soft_core    test_core_utils.c)
aead_add_test(aria        test_aria.c)
# SEED (RFC 4269) has its own key context, so its target is named seed_cipher
# rather than soft_seed to keep it clearly apart from the aead_key-based
# primitives above.
aead_add_test(seed_cipher  test_seed.c)
# DES / 3DES (FIPS 46-3, SP 800-67) likewise has its own key contexts.
aead_add_test(des          test_des.c)
# RC2 (RFC 2268) and IDEA likewise have their own key contexts.
aead_add_test(rc2          test_rc2.c)
aead_add_test(idea         test_idea.c)

# The soft tests include the private internal headers, so the source tree has
# to be on the include path for this directory only.
target_include_directories(test_soft_aes PRIVATE
    "${CMAKE_SOURCE_DIR}/src/core" "${CMAKE_SOURCE_DIR}/tests")
target_include_directories(test_soft_sm4 PRIVATE
    "${CMAKE_SOURCE_DIR}/src/core" "${CMAKE_SOURCE_DIR}/tests")
target_include_directories(test_camellia PRIVATE
    "${CMAKE_SOURCE_DIR}/src/core" "${CMAKE_SOURCE_DIR}/tests")
target_include_directories(test_soft_cmac PRIVATE
    "${CMAKE_SOURCE_DIR}/src/core" "${CMAKE_SOURCE_DIR}/tests")
target_include_directories(test_soft_chacha PRIVATE
    "${CMAKE_SOURCE_DIR}/src/core" "${CMAKE_SOURCE_DIR}/tests")
target_include_directories(test_soft_ghash PRIVATE
    "${CMAKE_SOURCE_DIR}/src/core" "${CMAKE_SOURCE_DIR}/tests")
target_include_directories(test_soft_sha256 PRIVATE
    "${CMAKE_SOURCE_DIR}/src/core" "${CMAKE_SOURCE_DIR}/tests")
target_include_directories(test_soft_core PRIVATE
    "${CMAKE_SOURCE_DIR}/src/core" "${CMAKE_SOURCE_DIR}/tests")
target_include_directories(test_aria PRIVATE
    "${CMAKE_SOURCE_DIR}/src/core" "${CMAKE_SOURCE_DIR}/tests")
target_include_directories(test_seed_cipher PRIVATE
    "${CMAKE_SOURCE_DIR}/src/core" "${CMAKE_SOURCE_DIR}/tests")
target_include_directories(test_des PRIVATE
    "${CMAKE_SOURCE_DIR}/src/core" "${CMAKE_SOURCE_DIR}/tests")
target_include_directories(test_rc2 PRIVATE
    "${CMAKE_SOURCE_DIR}/src/core" "${CMAKE_SOURCE_DIR}/tests")
target_include_directories(test_idea PRIVATE
    "${CMAKE_SOURCE_DIR}/src/core" "${CMAKE_SOURCE_DIR}/tests")

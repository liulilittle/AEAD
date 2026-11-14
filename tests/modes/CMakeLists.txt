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

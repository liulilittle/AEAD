add_executable(test_aead_net test_aead_net.c)

set_target_properties(test_aead_net PROPERTIES
    C_STANDARD 99
    C_STANDARD_REQUIRED ON
    C_EXTENSIONS OFF)

target_include_directories(test_aead_net PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/../../src/net")
target_link_libraries(test_aead_net PRIVATE aead aead_test_harness
                      Threads::Threads)
if(WIN32)
    target_link_libraries(test_aead_net PRIVATE ws2_32 mswsock)
endif()
target_compile_options(test_aead_net PRIVATE ${AEAD_C_WARNINGS})

add_test(NAME net_echo COMMAND test_aead_net)
set_tests_properties(net_echo PROPERTIES
    LABELS "unit"
    TIMEOUT 60
    FAIL_REGULAR_EXPRESSION "FAIL")

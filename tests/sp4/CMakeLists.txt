# SP4 new-ISA backend test (src/sp4).
#
# Only built when one of the SP4 ISA options is on; the per-ISA kernel files
# are additionally guarded by their own compiler macros, so a build for one ISA
# links only the kernels for that ISA.
if(AEAD_SP4_ANY)
    aead_add_test(sp4_kat test_sp4.c)

    target_include_directories(test_sp4_kat PRIVATE
        "${CMAKE_SOURCE_DIR}/src/core"
        "${CMAKE_SOURCE_DIR}/src/sp4"
        "${CMAKE_SOURCE_DIR}/tests")

    # Relative performance of the SP4 backend against the portable one, under
    # the same emulator.  Not registered with CTest: the number is only
    # meaningful as a same-process A/B ratio, and the absolute value is an
    # emulator artifact.
    add_executable(bench_sp4 bench_sp4.c)
    set_target_properties(bench_sp4 PROPERTIES
        C_STANDARD 99
        C_STANDARD_REQUIRED ON
        C_EXTENSIONS OFF)
    target_link_libraries(bench_sp4 PRIVATE aead)
    target_compile_options(bench_sp4 PRIVATE ${AEAD_C_WARNINGS})
    target_include_directories(bench_sp4 PRIVATE
        "${CMAKE_SOURCE_DIR}/src/core"
        "${CMAKE_SOURCE_DIR}/src/sp4"
        "${CMAKE_SOURCE_DIR}/include")
endif()

# x86-64 backend tests (src/x86): AES-NI, AVX2, VAES, AVX-512, GFNI and SHA-NI.
#
# Only built when the target really is x86-64; src/x86 is compiled only under
# AEAD_ARCH_X86_64, so on any other target these symbols do not exist.
#
# The test binary itself is compiled WITHOUT ISA flags on purpose: it reaches
# the kernels only through the published function pointers, so it cannot
# execute an instruction the CPU lacks.  That is what lets the same binary run
# under qemu-x86_64 -cpu qemu64 and prove that no AES/AVX instruction is
# executed when the CPU does not advertise it.
if(AEAD_ARCH_X86_64)
    aead_add_test(x86_backend test_x86_backend.c)

    target_include_directories(test_x86_backend PRIVATE
        "${CMAKE_SOURCE_DIR}/src/core"
        "${CMAKE_SOURCE_DIR}/src/x86"
        "${CMAKE_SOURCE_DIR}/tests")

    # AES-NI ARIA: KAT plus bulk parity against the portable kernel.
    aead_add_test(aesni_aria test_aesni_aria.c)

    target_include_directories(test_aesni_aria PRIVATE
        "${CMAKE_SOURCE_DIR}/src/core"
        "${CMAKE_SOURCE_DIR}/src/x86"
        "${CMAKE_SOURCE_DIR}/tests")

    # AES-NI Camellia: KAT plus bulk parity against the portable kernel.
    aead_add_test(aesni_camellia test_aesni_camellia.c)

    target_include_directories(test_aesni_camellia PRIVATE
        "${CMAKE_SOURCE_DIR}/src/core"
        "${CMAKE_SOURCE_DIR}/src/x86"
        "${CMAKE_SOURCE_DIR}/tests")

    # Bitsliced DES / DES-EDE3: KAT, non-broadcast differential, group
    # boundary, in-place and dispatch-publication tests.
    aead_add_test(des_bitsliced test_des_bitsliced.c)

    target_include_directories(test_des_bitsliced PRIVATE
        "${CMAKE_SOURCE_DIR}/src/core"
        "${CMAKE_SOURCE_DIR}/src/x86"
        "${CMAKE_SOURCE_DIR}/tests")

    # AES-NI SEED: KAT, non-broadcast lane coverage, bulk parity, scalar
    # helpers, slot publication and aead_backend_force() honour.
    aead_add_test(aesni_seed test_aesni_seed.c)

    target_include_directories(test_aesni_seed PRIVATE
        "${CMAKE_SOURCE_DIR}/src/core"
        "${CMAKE_SOURCE_DIR}/src/x86"
        "${CMAKE_SOURCE_DIR}/tests")

    # MD5 x4 (AVX2): RFC 1321 KAT through four lanes at once, multi-block and
    # zero-block parity against the portable kernel, plus gate/execution-count
    # assertions on the kernel's own counter.
    aead_add_test(md5_x4 test_md5_x4.c)

    target_include_directories(test_md5_x4 PRIVATE
        "${CMAKE_SOURCE_DIR}/src/core"
        "${CMAKE_SOURCE_DIR}/src/x86"
        "${CMAKE_SOURCE_DIR}/tests")

    # RC4 4-stream (AVX2): byte-identity with the portable RC4, same-key
    # independence, and gate/execution-count assertions on the kernel counter.
    aead_add_test(rc4_multi test_rc4_multi.c)

    target_include_directories(test_rc4_multi PRIVATE
        "${CMAKE_SOURCE_DIR}/src/core"
        "${CMAKE_SOURCE_DIR}/src/x86"
        "${CMAKE_SOURCE_DIR}/tests")

    # TSC cycles/byte for every backend.  Not registered with CTest: it takes
    # seconds and its numbers are only meaningful on an idle machine.
    #
    # MSVC is excluded: the timing loop is written with GCC inline asm
    # (`__asm__ __volatile__("rdtsc" ...)`), which cl.exe does not parse.  The
    # benchmark is a developer tool, not a correctness check, so the port is not
    # worth a second implementation -- the same measurements stay available on
    # the GCC/Clang builds, which are what the perf numbers are quoted from.
    if(NOT MSVC)
        add_executable(bench_x86 bench_x86.c)
        set_target_properties(bench_x86 PROPERTIES
            C_STANDARD 99
            C_STANDARD_REQUIRED ON
            C_EXTENSIONS OFF)
        target_link_libraries(bench_x86 PRIVATE aead)
        target_compile_options(bench_x86 PRIVATE ${AEAD_C_WARNINGS} ${AEAD_SANITIZE_FLAGS})
        target_link_options(bench_x86 PRIVATE ${AEAD_SANITIZE_FLAGS})
        target_include_directories(bench_x86 PRIVATE
            "${CMAKE_SOURCE_DIR}/src/core"
            "${CMAKE_SOURCE_DIR}/src/x86")
    endif()
endif()

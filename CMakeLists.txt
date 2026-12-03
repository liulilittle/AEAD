cmake_minimum_required(VERSION 3.16)

# ---------------------------------------------------------------------------
# Project
# ---------------------------------------------------------------------------
project(aead
        VERSION 1.0.0
        DESCRIPTION "Zero-dependency high-performance AEAD library"
        LANGUAGES C CXX)

list(APPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/cmake")

include(GNUInstallDirs)

# Threads is needed by the thread-safety test (and is harmless elsewhere: on
# platforms whose libc carries pthreads the imported target expands to nothing).
set(THREADS_PREFER_PTHREAD_FLAG ON)
find_package(Threads REQUIRED)

# ---------------------------------------------------------------------------
# Options
# ---------------------------------------------------------------------------
option(AEAD_BUILD_SHARED   "Build the shared library (aead_shared)"      OFF)
option(AEAD_BUILD_TESTS    "Build the test suite"                        ON)
option(AEAD_BUILD_BENCH    "Build the benchmark executables"             ON)
option(AEAD_SANITIZE       "Build with ASan (MSVC) or ASan+UBSan (GCC/Clang)" OFF)
# MSVC + AEAD_SANITIZE builds the portable backends only; see the AEAD_SANITIZE
# note below for the isolation matrix that motivates it.
option(AEAD_MSVC_ASAN_PORTABLE_ONLY
       "MSVC + AEAD_SANITIZE: build portable backends only (ASan miscompiles AVX-512/GFNI)" ON)
option(AEAD_STRICT_CT      "Enable constant-time hardening flags"        OFF)
option(AEAD_STRICT_WARNINGS "Enable the strict warning set"              ON)
# L3: the Boost.Asio TLS integration (aead::tls::stream) and the optional
# raw epoll+ET / IOCP socket layer.  OFF by default so the core library keeps
# its zero-dependency C99 contract; ON pulls in Boost.Asio (header-only) and,
# for the interop test, OpenSSL.
option(AEAD_BUILD_ASIO      "Build the Boost.Asio TLS integration (L3)"   OFF)

# ---------------------------------------------------------------------------
# Target architecture
# ---------------------------------------------------------------------------
string(TOLOWER "${CMAKE_SYSTEM_PROCESSOR}" AEAD_PROC)

# Architecture gates. They are auto-detected but exposed as cache options so a
# build can force (or disable) the accelerated source directories explicitly:
#   -DAEAD_ARCH_X86_64=OFF   -DAEAD_ARCH_ARM64=ON
set(_aead_auto_x86 OFF)
set(_aead_auto_arm OFF)
if(AEAD_PROC MATCHES "^(x86_64|amd64|x64)$")
    set(_aead_auto_x86 ON)
elseif(AEAD_PROC MATCHES "^(aarch64|arm64|armv8)")
    set(_aead_auto_arm ON)
endif()

# SP4 new ISA backends (src/sp4).  Each is auto-detected from the target
# processor and can be forced with -DAEAD_ARCH_<ISA>=ON/OFF.
set(_aead_auto_riscv64 OFF)
set(_aead_auto_ppc64le OFF)
set(_aead_auto_s390x OFF)
set(_aead_auto_mips64 OFF)
set(_aead_auto_loongarch64 OFF)
if(AEAD_PROC MATCHES "^(riscv64|riscv64gc|riscv64imafdc)$")
    set(_aead_auto_riscv64 ON)
elseif(AEAD_PROC MATCHES "^(powerpc64le|ppc64le|powerpc64)$")
    set(_aead_auto_ppc64le ON)
elseif(AEAD_PROC MATCHES "^s390x$")
    set(_aead_auto_s390x ON)
elseif(AEAD_PROC MATCHES "^(mips64|mips64el|mips64r6|mips64-linux-gnuabi64)$")
    set(_aead_auto_mips64 ON)
elseif(AEAD_PROC MATCHES "^loongarch64$")
    set(_aead_auto_loongarch64 ON)
endif()

option(AEAD_ARCH_X86_64 "Include src/x86/*.c (x86-64 backends)" ${_aead_auto_x86})
option(AEAD_ARCH_ARM64  "Include src/arm/*.c (AArch64 backends)" ${_aead_auto_arm})
option(AEAD_ARCH_RISCV64    "Include src/sp4 (RISC-V 64 RVV)" ${_aead_auto_riscv64})
option(AEAD_ARCH_PPC64LE    "Include src/sp4 (PowerPC64LE VSX)" ${_aead_auto_ppc64le})
option(AEAD_ARCH_S390X      "Include src/sp4 (s390x KVX)" ${_aead_auto_s390x})
option(AEAD_ARCH_MIPS64     "Include src/sp4 (MIPS64 MSA)" ${_aead_auto_mips64})
option(AEAD_ARCH_LOONGARCH64 "Include src/sp4 (LoongArch64 LSX)" ${_aead_auto_loongarch64})

# AArch32 (ARMv7-A + optional ARMv8 crypto extension).  The same src/arm tree is
# reused: the AES/PMULL/GHASH/GCM/XTS kernels are written against intrinsics
# that exist in both ABIs, and each file is compiled with the crypto FPU so the
# assembler can encode AESE/VMULL.P64.  Files whose kernel only exists on
# AArch64 (SHA-512 CE, SM4E) stay compiled out by their own __aarch64__ gates
# and degrade to portable stubs.
#
# It is a separate option from AEAD_ARCH_ARM64 because the *runtime* feature
# detection differs (AArch32 splits AES/PMULL/SHA out into AT_HWCAP2) and
# because a build for a plain ARMv7-A CPU must not silently assume crypto.
if(AEAD_PROC MATCHES "^(arm|armv7|armv7l|armv7-a)$")
    set(_aead_auto_arm32 ON)
else()
    set(_aead_auto_arm32 OFF)
endif()
option(AEAD_ARCH_ARM32  "Include src/arm/*.c for AArch32 (ARMv7-A + crypto extension)" ${_aead_auto_arm32})

message(STATUS "aead: processor='${CMAKE_SYSTEM_PROCESSOR}' x86_64=${AEAD_ARCH_X86_64} arm64=${AEAD_ARCH_ARM64} arm32=${AEAD_ARCH_ARM32} riscv64=${AEAD_ARCH_RISCV64} ppc64le=${AEAD_ARCH_PPC64LE} s390x=${AEAD_ARCH_S390X} mips64=${AEAD_ARCH_MIPS64} loongarch=${AEAD_ARCH_LOONGARCH64}")

# AArch64 and AArch32 are the same source tree; enabling either one pulls it in.
set(AEAD_ARM_ANY OFF)
if(AEAD_ARCH_ARM64 OR AEAD_ARCH_ARM32)
    set(AEAD_ARM_ANY ON)
endif()

# SP4: src/sp4 is a shared tree; any one of the new ISA options pulls it in.
# The per-ISA kernel files are additionally guarded by their own compiler
# macros, so a build for one ISA links only the kernels for that ISA.
set(AEAD_SP4_ANY OFF)
if(AEAD_ARCH_RISCV64 OR AEAD_ARCH_PPC64LE OR AEAD_ARCH_S390X OR
   AEAD_ARCH_MIPS64 OR AEAD_ARCH_LOONGARCH64)
    set(AEAD_SP4_ANY ON)
endif()

# ---------------------------------------------------------------------------
# Language standards: C99 strictly, C++11 for the header-only wrapper
# ---------------------------------------------------------------------------
set(CMAKE_C_STANDARD 99)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)

set(CMAKE_CXX_STANDARD 11)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE "Release" CACHE STRING "Build type" FORCE)
endif()

# ---------------------------------------------------------------------------
# Source collection
#
# Every directory is optional: a missing or empty directory simply contributes
# no sources. The library never fails to configure because a backend is not
# applicable to the current target.
# ---------------------------------------------------------------------------
set(AEAD_SRC_DIR "${CMAKE_CURRENT_SOURCE_DIR}/src")

# MSVC + ASan: build the portable backends only (see the AEAD_SANITIZE note).
if(MSVC AND AEAD_SANITIZE AND AEAD_MSVC_ASAN_PORTABLE_ONLY)
    set(AEAD_ARCH_X86_64 OFF CACHE BOOL "" FORCE)
    message(STATUS "aead: MSVC + AEAD_SANITIZE -> x86 backends disabled "
                   "(ASan miscompiles AVX-512/GFNI here; see CMakeLists.txt)")
endif()

file(GLOB AEAD_CORE_SOURCES  CONFIGURE_DEPENDS "${AEAD_SRC_DIR}/core/*.c")
file(GLOB AEAD_SOFT_SOURCES  CONFIGURE_DEPENDS "${AEAD_SRC_DIR}/soft/*.c")
file(GLOB AEAD_MODES_SOURCES CONFIGURE_DEPENDS "${AEAD_SRC_DIR}/modes/*.c")
file(GLOB AEAD_AEAD_SOURCES  CONFIGURE_DEPENDS "${AEAD_SRC_DIR}/aead/*.c")

set(AEAD_X86_SOURCES "")
set(AEAD_ARM_SOURCES "")

if(AEAD_ARCH_X86_64)
    file(GLOB AEAD_X86_SOURCES CONFIGURE_DEPENDS "${AEAD_SRC_DIR}/x86/*.c")
endif()

if(AEAD_ARM_ANY)
    file(GLOB AEAD_ARM_SOURCES CONFIGURE_DEPENDS "${AEAD_SRC_DIR}/arm/*.c")
endif()

set(AEAD_SP4_SOURCES "")
if(AEAD_SP4_ANY)
    file(GLOB AEAD_SP4_SOURCES CONFIGURE_DEPENDS "${AEAD_SRC_DIR}/sp4/*.c")
endif()

set(AEAD_NET_SOURCES "")
if(AEAD_BUILD_ASIO)
    file(GLOB AEAD_NET_SOURCES CONFIGURE_DEPENDS "${AEAD_SRC_DIR}/net/*.c")
endif()

set(AEAD_SOURCES
    ${AEAD_CORE_SOURCES}
    ${AEAD_SOFT_SOURCES}
    ${AEAD_MODES_SOURCES}
    ${AEAD_AEAD_SOURCES}
    ${AEAD_X86_SOURCES}
    ${AEAD_ARM_SOURCES}
    ${AEAD_SP4_SOURCES}
    ${AEAD_NET_SOURCES})

# Fallback: never fail on an empty tree.
if(NOT AEAD_SOURCES)
    set(AEAD_FALLBACK_PLACEHOLDER "${AEAD_SRC_DIR}/core/aead_placeholder.c")
    if(EXISTS "${AEAD_FALLBACK_PLACEHOLDER}")
        message(STATUS "aead: no sources found, using ${AEAD_FALLBACK_PLACEHOLDER}")
        set(AEAD_SOURCES "${AEAD_FALLBACK_PLACEHOLDER}")
    else()
        set(AEAD_GENERATED_DIR "${CMAKE_CURRENT_BINARY_DIR}/generated")
        file(MAKE_DIRECTORY "${AEAD_GENERATED_DIR}")
        file(WRITE "${AEAD_GENERATED_DIR}/aead_placeholder.c"
"/* Auto-generated fallback: the source tree is empty. */
const char *aead_version_string(void);
const char *aead_version_string(void)
{
    return \"aead 0.0.0\";
}
")
        message(STATUS "aead: no sources found, generated a placeholder")
        set(AEAD_SOURCES "${AEAD_GENERATED_DIR}/aead_placeholder.c")
    endif()
endif()

list(LENGTH AEAD_SOURCES AEAD_SOURCE_COUNT)
message(STATUS "aead: ${AEAD_SOURCE_COUNT} source file(s), x86=${AEAD_X86_SOURCES}")

# ---------------------------------------------------------------------------
# Warning / hardening flag sets
# ---------------------------------------------------------------------------
set(AEAD_C_WARNINGS "")
set(AEAD_CXX_WARNINGS "")

if(AEAD_STRICT_WARNINGS)
    if(MSVC)
        # /permissive- is C++-only: it must never be applied to C sources.
        # _CRT_SECURE_NO_WARNINGS matches scripts/build-msvc.ps1: the portable C
        # code calls getenv()/strcpy() deliberately, and C4996 is not a defect
        # here.  Without it the CMake path warns where the script path does not.
        set(AEAD_C_WARNINGS   /W4 /D_CRT_SECURE_NO_WARNINGS)
        set(AEAD_CXX_WARNINGS /W4 /permissive- /D_CRT_SECURE_NO_WARNINGS)
    else()
        set(AEAD_C_WARNINGS
            -Wall -Wextra -Wpedantic -Werror
            -Wshadow -Wconversion -Wsign-conversion -Wcast-align
            -Wstrict-prototypes -Wmissing-prototypes)
        set(AEAD_CXX_WARNINGS
            -Wall -Wextra -Wpedantic -Werror
            -Wshadow -Wconversion -Wsign-conversion -Wcast-align)
    endif()
endif()

set(AEAD_SANITIZE_FLAGS "")
if(AEAD_SANITIZE)
    if(MSVC)
        # MSVC has shipped AddressSanitizer since VS 2019 16.9 (/fsanitize=address,
        # x64 and x86 only).  UBSan has no MSVC equivalent, so the MSVC build gets
        # ASan alone; the GCC/Clang builds keep ASan+UBSan below.  Verified on
        # MSVC 19.44: a one-past-the-end stack write is reported as
        # "stack-buffer-overflow" and the process aborts with exit 1.
        set(AEAD_SANITIZE_FLAGS /fsanitize=address /Zi)

        # MSVC 19.44 MISCOMPILES the AVX-512 and GFNI translation units when
        # /fsanitize=address is combined with /arch:AVX512 or /arch:AVX2.  The
        # symptom is silent wrong output, not an ASan report: test_aead_gcm's
        # fused-bulk case produces different ciphertext on every run for the
        # AVX512 and GFNI backends (AEAD_BACKEND_AVX512=5, AEAD_BACKEND_GFNI=6)
        # while backends 1-4 stay correct.
        #
        # Isolation (same machine and CPU):
        #   MSVC ASan  + x86 backends          -> fused-bulk fails
        #   MSVC ASan  + AEAD_ARCH_X86_64=OFF  -> 8 of 8 pass
        #   MSVC no ASan + x86 backends        -> 8 of 8 pass
        #   GCC  ASan  + x86 backends          -> 8 of 8 pass
        # A standalone 64-byte zmm round trip survives MSVC ASan intact, so this
        # is specific to how those kernels are compiled, not a general AVX-512
        # or ASan limitation, and it is not the known sanitizer
        # known sanitizer stack-misalignment bug (ASAN_OPTIONS=
        # detect_stack_use_after_return=0 does not help).
        #
        # Mitigation lives at the source-collection block above: an MSVC+ASan
        # build sets AEAD_ARCH_X86_64=OFF, so only the portable backends are
        # compiled.  Dropping whole x86 symbols is not an option (aead_dispatch.c
        # refers to them unconditionally), and per-file sanitizer removal does
        # not work either because CMake's target-level COMPILE_OPTIONS are
        # additive.  The accelerated kernels keep their coverage from the
        # non-ASan MSVC build and from the GCC/Clang ASan builds.
    else()
        set(AEAD_SANITIZE_FLAGS -fsanitize=address,undefined -fno-omit-frame-pointer -fno-sanitize-recover=all)
    endif()
endif()

set(AEAD_CT_FLAGS "")
if(AEAD_STRICT_CT)
    if(MSVC)
        message(WARNING "aead: AEAD_STRICT_CT is not supported with MSVC, ignoring")
    else()
        set(AEAD_CT_FLAGS -fno-builtin-memcmp -fno-builtin-memcpy)
    endif()
endif()

# ---------------------------------------------------------------------------
# Per-file ISA flags for accelerated translation units
# ---------------------------------------------------------------------------
function(aead_apply_isa_flags target)
    if(MSVC)
        include(msvc_arch_props)
        foreach(src IN LISTS ARGN)
            aead_msvc_arch_options("${src}" _opts)
            if(_opts)
                # Source-file properties are directory scoped and therefore
                # apply to both aead and aead_shared, which is intended.
                set_source_files_properties("${src}" PROPERTIES
                                            COMPILE_OPTIONS "${_opts}")
            endif()
        endforeach()
        return()
    endif()

    foreach(src IN LISTS ARGN)
        get_filename_component(_name "${src}" NAME)
        set(_opts "")

        if(_name MATCHES "_avx512\\.c$" OR _name MATCHES "_vaes512\\.c$" OR
           _name MATCHES "^ghash_vpclmul\\.c$")
            set(_opts -mavx512f -mavx512vl -mavx512bw -mvaes -mvpclmulqdq -maes -mpclmul)
            # clang 18.1.3 MISCOMPILES these two kernels when it inlines the
            # wide GHASH fold helpers: correct ciphertext, wrong tag, as soon as
            # the input spans three or more 512-byte groups.  Reproduced at
            # every -O level, silent under ASan/UBSan, and fixed only by
            # disabling inlining.  gcc is correct at every level, so the flag is
            # clang-only.  -fno-inline-functions is the mildest setting that
            # works: it still honours always_inline, unlike -fno-inline.
            if(CMAKE_C_COMPILER_ID MATCHES "Clang")
                list(APPEND _opts -fno-inline-functions)
            endif()
        elseif(_name MATCHES "_vaes\.c$")
            set(_opts -mavx2 -mvaes -mpclmul -maes)
        elseif(_name STREQUAL "sha512_avx2.c")
            # OpenSSL-form round function: BMI1 ANDN (Ch) and BMI2 RORX
            # (Sigma0/Sigma1).  The schedule is scalar, so no -mavx2 is
            # needed for it, but the file is named _avx2.c and the kernel is
            # the x86 SHA-512 entry point.
            set(_opts -mavx2 -maes -mpclmul -mbmi -mbmi2)
        elseif(_name STREQUAL "blake2b_avx2.c")
            # 4-lane BLAKE2b AVX2 bulk kernel: pure AVX2, no AES-NI/PCLMUL.
            set(_opts -mavx2)
        elseif(_name MATCHES "_avx2\.c$")
            set(_opts -mavx2 -maes -mpclmul)
        elseif(_name MATCHES "_gfni\\.c$")
            set(_opts -mgfni -mavx2 -msse4.1)
        elseif(_name MATCHES "_bmi\\.c$")
            set(_opts -mbmi)
        elseif(_name MATCHES "_shani\\.c$")
            set(_opts -msha -mssse3 -msse4.1)
        elseif(_name MATCHES "^ghash_pclmul\\.c$")
            set(_opts -mpclmul -msse4.1 -maes)
        elseif(_name MATCHES "^aesni_aria\\.c$")
            # ARIA with AES-NI S-boxes uses _mm_shuffle_epi8 (SSSE3) and
            # _mm_aesenclast_si128 (AES-NI); without these the intrinsics are
            # always_inline and fail to compile.
            set(_opts -maes -msse4.1 -mssse3)
        elseif(_name MATCHES "^aesni_camellia\\.c$")
            # Camellia with AES-NI S-boxes: same intrinsics as ARIA
            # (_mm_shuffle_epi8 + _mm_aesenclast_si128), so the same flags.
            set(_opts -maes -msse4.1 -mssse3)
        elseif(_name MATCHES "^aesni_seed\\.c$")
            # SEED with AES-NI S-boxes: same intrinsics as ARIA/Camellia
            # (_mm_shuffle_epi8 + _mm_aesenclast_si128), so the same flags.
            set(_opts -maes -msse4.1 -mssse3)
        elseif(_name MATCHES "^des_bitsliced\\.c$")
            # Bitsliced DES uses only SSE2 intrinsics (_mm_andnot_si128 and
            # friends).  SSE2 is the x86-64 baseline, so no AES-NI/AVX gate is
            # needed; the flag makes the requirement explicit.
            set(_opts -msse2)
        elseif(_name MATCHES "^aesni_.*\\.c$")
            set(_opts -maes -msse4.1)
        elseif(_name MATCHES "_ce\\.c$" OR _name MATCHES "_neon\\.c$" OR
               _name STREQUAL "arm_digest_cpu.c")
            # Controlled by the cross toolchain file (-march=armv8-a+crypto).
            # sha512_ce.c needs FEAT_SHA512, which gcc gates behind +sha3
            # (the SHA-512 extension ships in the SHA3 feature group); plain
            # +crypto does NOT enable vsha512hq_u64 and fails to compile.
            #
            # arm_digest_cpu.c emits no crypto instruction -- it only calls
            # getauxval -- but it is gated on __ARM_FEATURE_CRYPTO so that the
            # capability query and the kernels it authorises are compiled under
            # exactly the same conditions.  Without this it silently compiled to
            # the "return 0" stub and the ARM32 SHA-1/SHA-256 CE kernels were
            # unreachable even on a CPU that advertises them (found by comparing
            # executed work on cortex-a15 vs max: identical, i.e. never used).
            if(AEAD_ARCH_ARM32)
                # AArch32 keeps the ARMv7-A base ISA (so nothing ARMv8-only
                # leaks into the object) and enables the crypto extension
                # through the FPU selection instead.  This is what lets the
                # assembler encode AESE/AESD/AESMC/VMULL.P64 while the same
                # binary still runs on a plain ARMv7-A core -- the runtime
                # HWCAP2 check decides whether the kernel may be called.
                #
                # NOTE: clang 18 cannot build this set.  It rejects +aes/+sha2
                # on armv7-a ("extension not supported"), and its arm_neon.h
                # defines poly128_t only under __aarch64__, so every
                # vmull_p64 caller (ghash_pmull.c, gcm_ce.c, xts_ce.c) fails.
                # GCC is therefore the only supported ARM32 compiler; the
                # clang AArch64 tree covers the shared kernels.
                set(_opts -march=armv7-a -mfpu=crypto-neon-fp-armv8)
            elseif(_name STREQUAL "sha512_ce.c")
                set(_opts -march=armv8.2-a+sha3)
            else()
                set(_opts "")
            endif()
        elseif(_name STREQUAL "sve2_kernels.c")
            # SVE2 SHA-256 / ChaCha20 kernels: the base toolchain march
            # (armv8-a+crypto) does not enable SVE2, so without this flag the
            # ACLE intrinsics silently compile to scalar fallbacks (or fail).
            # +sve2 requires armv8.2-a or later, and SVE2 is AArch64-only --
            # AArch32 has no SVE, so the flag must not be added there.
            if(AEAD_ARCH_ARM64)
                set(_opts -march=armv8.2-a+crypto+sve2)
            else()
                set(_opts "")
            endif()
        elseif(AEAD_ARCH_LOONGARCH64 AND _name MATCHES "^loongarch64\\.c$")
            # LSX AES uses the vector extension in a single-block kernel; keep
            # the rest of SP4 and the backend dispatch code at the base ISA.
            set(_opts -mlsx)
        elseif(AEAD_ARCH_MIPS64 AND _name MATCHES "^mips64\\.c$")
            # MSA AES.  The base ISA stays mips64r2 (the toolchain default) so
            # the object still runs on cores without MSA: the file's own
            # runtime probe decides at first use, exactly like the LSX branch
            # above.  -mmsa only permits the encodings; it does not raise the
            # -march level.
            set(_opts -mmsa)
        elseif(AEAD_ARCH_PPC64LE AND _name MATCHES "^ppc64le\\.c$")
            # POWER8 vector crypto: vcipher/vncipher/vpmsumd.  The table and
            # the shared kernels are compiled without ISA flags on purpose.
            set(_opts -mcpu=power8 -maltivec -mvsx)
        elseif(AEAD_ARCH_RISCV64 AND _name MATCHES "^riscv64_rvv\\.c$")
            # RVV ChaCha20 only.  -march is per translation unit, so the vector
            # extension is granted to this file alone: riscv64.c keeps the base
            # ISA and a CPU with Zkn but no V still loads the AES kernels.
            # The file's own SIGILL probe decides at first use.
            set(_opts -march=rv64imafdcv_zkn_zknd)
        endif()
        # (s390x publishes VX ChaCha20 through inline assembly inside the
        # base-ISA riscv64-style file, so it needs no per-file option: measured
        # that plain -O2 accepts the vector mnemonics.)
        # The other SP4 backends (RISC-V 64, s390x) publish portable kernels
        # only, so there is no per-file ISA option. Their backend ids are gated
        # at runtime instead (aead_cpu.c).

        if(_opts)
            # Source-file properties are directory scoped: both aead and
            # aead_shared are created in this directory, so the ISA flags apply
            # to both. TARGET_DIRECTORY needs CMake >= 3.18, which we avoid.
            string(REPLACE " " ";" _opt_list "${_opts}")
            set_source_files_properties("${src}" PROPERTIES
                                        COMPILE_OPTIONS "${_opt_list}")
        endif()
    endforeach()
endfunction()

# ---------------------------------------------------------------------------
# Library targets
# ---------------------------------------------------------------------------
function(aead_configure_target target)
    target_sources(${target} PRIVATE ${AEAD_SOURCES})
    set_target_properties(${target} PROPERTIES
        C_STANDARD 99
        C_STANDARD_REQUIRED ON
        C_EXTENSIONS OFF
        OUTPUT_NAME "${target}")

    target_compile_options(${target} PRIVATE ${AEAD_C_WARNINGS} ${AEAD_SANITIZE_FLAGS} ${AEAD_CT_FLAGS})
    target_link_options(${target} PRIVATE ${AEAD_SANITIZE_FLAGS})

    if(AEAD_ARCH_X86_64)
        target_compile_definitions(${target} PRIVATE AEAD_ARCH_X86_64=1)
    endif()
    if(AEAD_ARCH_ARM64 OR AEAD_ARCH_ARM32)
        # AEAD_ARCH_ARM64 means "the src/arm crypto backend tree is present",
        # which is true for both AArch64 and AArch32.  The ABI-specific parts
        # are selected inside the sources with __aarch64__/__arm__, and the
        # runtime feature words differ (see arm_digest_cpu.c).
        target_compile_definitions(${target} PRIVATE AEAD_ARCH_ARM64=1)
    endif()
    if(AEAD_ARCH_ARM32)
        target_compile_definitions(${target} PRIVATE AEAD_ARCH_ARM32=1)
    endif()
    if(AEAD_ARCH_RISCV64)
        target_compile_definitions(${target} PRIVATE AEAD_ARCH_RISCV64=1)
    endif()
    if(AEAD_ARCH_PPC64LE)
        target_compile_definitions(${target} PRIVATE AEAD_ARCH_PPC64LE=1)
    endif()
    if(AEAD_ARCH_S390X)
        target_compile_definitions(${target} PRIVATE AEAD_ARCH_S390X=1)
    endif()
    if(AEAD_ARCH_MIPS64)
        target_compile_definitions(${target} PRIVATE AEAD_ARCH_MIPS64=1)
    endif()
    if(AEAD_ARCH_LOONGARCH64)
        target_compile_definitions(${target} PRIVATE AEAD_ARCH_LOONGARCH64=1)
    endif()

    target_include_directories(${target} PUBLIC
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
        $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>)

    # The backend reporting hook is supplied by the test harness as a strong
    # symbol.  GCC/Clang additionally get a weak fallback inside the library;
    # MSVC has no weak symbols, so there the library must not define it at all
    # and AEAD_TESTING has to be defined for the test build -- otherwise
    # aead_dispatch.c emits a strong definition that collides with the harness
    # one and the link fails with LNK2005 (verified on MSVC 19.44).
    if(AEAD_BUILD_TESTS)
        target_compile_definitions(${target} PRIVATE AEAD_TESTING=1)
        target_include_directories(${target} PRIVATE
            "${CMAKE_CURRENT_SOURCE_DIR}/tests/harness")
    endif()

    aead_apply_isa_flags(${target} ${AEAD_X86_SOURCES} ${AEAD_ARM_SOURCES}
                         ${AEAD_SP4_SOURCES})

    if(CMAKE_CROSSCOMPILING AND AEAD_SP4_ANY)
        # GCC 13's PowerPC/s390x backends flag pre-existing invariants in two
        # portable files: aead_ocb.c (buflen is a uint8_t documented as 0..15)
        # and rsa_soft.c (dbmask/db sizes are runtime values).  The aarch64 and
        # x86 builds do not trip them; these are target-specific false
        # positives.  Suppress them for the SP4 cross builds so the new-ISA
        # libraries still build warning-free.  Neither file is part of SP4.
        set(_sp4_wno_files
            "${AEAD_SRC_DIR}/aead/aead_ocb.c"
            "${AEAD_SRC_DIR}/soft/rsa_soft.c")
        foreach(_sp4_wno ${_sp4_wno_files})
            if(EXISTS "${_sp4_wno}")
                if(CMAKE_C_COMPILER_ID MATCHES "GNU")
                    set_source_files_properties("${_sp4_wno}"
                        PROPERTIES COMPILE_OPTIONS "-Wno-stringop-overflow")
                endif()
            endif()
        endforeach()
    endif()
endfunction()

add_library(aead STATIC)
aead_configure_target(aead)
add_library(aead::aead ALIAS aead)

if(AEAD_BUILD_SHARED)
    add_library(aead_shared SHARED)
    aead_configure_target(aead_shared)
    set_target_properties(aead_shared PROPERTIES OUTPUT_NAME aead_shared)
    add_library(aead::shared ALIAS aead_shared)
endif()

# Header-only C++11 wrapper.
add_library(aead_cxx INTERFACE)
target_include_directories(aead_cxx INTERFACE
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
        $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>)
target_compile_features(aead_cxx INTERFACE cxx_std_11)
target_link_libraries(aead_cxx INTERFACE aead)
add_library(aead::cxx ALIAS aead_cxx)
# install(EXPORT ... NAMESPACE aead::) names an imported target after the TARGET
# name, so without this the install tree exports `aead::aead_cxx` while the
# in-tree alias -- and every piece of documentation -- says `aead::cxx`.  A
# consumer that follows the docs then fails with "Target aead::cxx not found".
# EXPORT_NAME keeps the two spellings identical.
set_target_properties(aead_cxx PROPERTIES EXPORT_NAME cxx)

# ---------------------------------------------------------------------------
# Install rules
#
# Every public header is installed, including the C++ wrapper aead.hpp: it is
# header-only, so no extra target or linkage is needed.  A consumer that only
# wants `aead::cxx` still gets the C library through the INTERFACE link.
# ---------------------------------------------------------------------------
install(TARGETS aead EXPORT aeadTargets
        ARCHIVE DESTINATION "${CMAKE_INSTALL_LIBDIR}")
install(TARGETS aead_cxx EXPORT aeadTargets)

if(AEAD_BUILD_SHARED)
    install(TARGETS aead_shared EXPORT aeadTargets
            LIBRARY DESTINATION "${CMAKE_INSTALL_LIBDIR}")
endif()

install(DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/include/aead"
        DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}"
        FILES_MATCHING PATTERN "*.h" PATTERN "*.hpp")

install(EXPORT aeadTargets
        FILE aeadTargets.cmake
        NAMESPACE aead::
        DESTINATION "${CMAKE_INSTALL_LIBDIR}/cmake/aead")

# Package config, so `find_package(aead REQUIRED)` works from the install tree.
# Measured gap: without these two files a minimal downstream project failed to
# configure with "Could not find a package configuration file provided by aead".
include(CMakePackageConfigHelpers)
configure_package_config_file(
    "${CMAKE_CURRENT_SOURCE_DIR}/cmake/aeadConfig.cmake.in"
    "${CMAKE_CURRENT_BINARY_DIR}/aeadConfig.cmake"
    INSTALL_DESTINATION "${CMAKE_INSTALL_LIBDIR}/cmake/aead")
write_basic_package_version_file(
    "${CMAKE_CURRENT_BINARY_DIR}/aeadConfigVersion.cmake"
    VERSION "${PROJECT_VERSION}"
    COMPATIBILITY SameMajorVersion)
install(FILES
        "${CMAKE_CURRENT_BINARY_DIR}/aeadConfig.cmake"
        "${CMAKE_CURRENT_BINARY_DIR}/aeadConfigVersion.cmake"
        DESTINATION "${CMAKE_INSTALL_LIBDIR}/cmake/aead")

# ---------------------------------------------------------------------------
# Tests / benchmarks
# ---------------------------------------------------------------------------
if(AEAD_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()

if(AEAD_BUILD_BENCH)
    if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/bench/CMakeLists.txt")
        add_subdirectory(bench)
    else()
        message(STATUS "aead: bench/ not present yet, skipping benchmarks")
    endif()
endif()

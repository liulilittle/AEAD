# MSVC per-file architecture properties.
#
# Included from the root CMakeLists.txt through aead_apply_isa_flags().
# A future contributor can add more mappings here without touching the root
# file. The function fills the caller's variable with the COMPILE_OPTIONS list
# for a single source file.
#
# Note: MSVC only accepts one /arch level per translation unit. Files that need
# AVX-512 are compiled with /arch:AVX512, which also permits AVX2/SSE code in
# the same file. Intrinsics that are not enabled by /arch (VAES, VPCLMULQDQ,
# GFNI, SHA, AES-NI) are all available under /arch:AVX2 or /arch:AVX512 as
# long as <immintrin.h> is used, so no extra switch is required.
#
# The /D__AVX512__ style macros requested by the build contract are provided so
# that the implementation can gate code paths with the preprocessor.

function(aead_msvc_arch_options src out_var)
    get_filename_component(_name "${src}" NAME)
    set(_opts "")

    if(_name MATCHES "_avx512\\.c$")
        set(_opts /arch:AVX512 /D__AVX512__=1 /D__AVX2__=1)
    elseif(_name MATCHES "_vaes\\.c$")
        set(_opts /arch:AVX2 /D__VAES__=1 /D__AVX2__=1)
    elseif(_name MATCHES "_avx2\\.c$")
        set(_opts /arch:AVX2 /D__AVX2__=1)
    elseif(_name MATCHES "_gfni\\.c$")
        set(_opts /arch:AVX2 /D__GFNI__=1 /D__AVX2__=1)
    elseif(_name MATCHES "_shani\\.c$")
        set(_opts /D__SHA__=1)
    elseif(_name MATCHES "_pclmul\\.c$")
        set(_opts /D__PCLMUL__=1)
    elseif(_name MATCHES "^aesni_.*\\.c$")
        set(_opts /D__AESNI__=1)
    elseif(_name MATCHES "_ce\\.c$" OR _name MATCHES "_neon\\.c$")
        set(_opts "")
    endif()

    set(${out_var} "${_opts}" PARENT_SCOPE)
endfunction()

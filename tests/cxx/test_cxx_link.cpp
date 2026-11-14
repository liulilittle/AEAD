/*
 * C++11 smoke test.
 *
 * Verifies that:
 *   - the C API is callable from C++ (extern "C" linkage through the header),
 *   - the aead_cxx INTERFACE target propagates cxx_std_11,
 *   - the harness works from a C++ translation unit.
 */
#include "runner.h"

#include <aead/aead_version.h>

#include <cstdio>
#include <cstring>
#include <string>

AEAD_TEST(cxx_version_string)
{
    const char *v = aead_version_string();

    AEAD_CHECK(v != nullptr);
    if (v == nullptr) {
        return;
    }
    std::string s(v);
    /* The public header is the single source of truth for the version string.
     * Restating a literal here (the old test pinned "aead ") lets the test
     * agree with a stale implementation instead of the contract. */
    AEAD_CHECK_MSG(s == AEAD_VERSION_STRING, v);
    AEAD_CHECK((unsigned)aead_version_number() == (unsigned)AEAD_VERSION_NUMBER);
    printf("  version: %s\n", v);
}

AEAD_TEST(cxx_uses_cxx11)
{
#if defined(_MSVC_LANG)
    AEAD_CHECK_MSG(_MSVC_LANG >= 201103L, "C++11 or newer required");
#elif defined(__cplusplus)
    AEAD_CHECK_MSG(__cplusplus >= 201103L, "C++11 or newer required");
#endif
    std::string a("aead");
    std::string b = a + "-cxx";
    AEAD_CHECK(b == "aead-cxx");
}

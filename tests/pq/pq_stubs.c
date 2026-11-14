/*
 * pq_stubs.c -- minimal stand-ins for the core symbols the PQ test does not
 * need, so the ML-KEM test can be built and run standalone (and under the
 * s390x cross compiler) without pulling in the whole dispatch layer.
 *
 * Only used by the manual build commands documented in tests/pq/CMakeLists.txt
 * and tests/pq/stress_mlkem.c; the CMake target links the real library.
 */
#include "aead_soft_internal.h"

int aead_backend_available(aead_backend backend);

int aead_backend_available(aead_backend backend)
{
    (void)backend;
    return 0;
}

aead_backend aead_cpu_forced_get(void)
{
    return AEAD_BACKEND_AUTO;
}

aead_status aead_soft_selftest(void)
{
    return AEAD_OK;
}

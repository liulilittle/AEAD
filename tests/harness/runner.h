/*
 * Minimal dependency-free C test runner.
 *
 * Usage:
 *   AEAD_TEST(my_case) { AEAD_CHECK(1 + 1 == 2); }
 *
 * Tests register themselves through a constructor at program start-up, so a
 * test translation unit only needs to be linked against this harness; no
 * generated registry and no manual list maintenance is required.
 *
 * The runner is intentionally not thread-safe and never calls malloc.
 */
#ifndef AEAD_TESTS_HARNESS_RUNNER_H
#define AEAD_TESTS_HARNESS_RUNNER_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef void (*aead_test_fn)(void);

typedef struct aead_test_case {
    const char *name;
    aead_test_fn fn;
} aead_test_case;

/* Registration entry point used by the AEAD_TEST macro. Returns 0 on success
 * and -1 when the fixed-size registry is full. */
int aead_test_register(const char *name, aead_test_fn fn);

/* Check primitives. Prefer the macros below; they capture file/line/expr. */
void aead_test_check(int cond, const char *expr, const char *file, int line,
                     const char *msg);
void aead_test_check_mem(const void *actual, const void *expected, size_t len,
                         const char *actual_expr, const char *expected_expr,
                         const char *file, int line);
void aead_test_check_u64(uint64_t actual, uint64_t expected,
                         const char *actual_expr, const char *expected_expr,
                         const char *file, int line);

/* Name of the test currently executing ("" outside of a test). */
const char *aead_test_name(void);

/* Number of failed checks in the test currently executing. */
int aead_test_failures(void);

/* Value of AEAD_FORCE_BACKEND, or NULL when unset. The harness only forwards
 * this variable: the library under test reads it itself. */
const char *aead_test_forced_backend(void);

/* Skip the running test because the environment cannot exercise it (for
 * example AEAD_FORCE_BACKEND names a backend the host CPU lacks).  A skipped
 * test is neither passed nor failed; it is reported separately so it cannot
 * masquerade as coverage.  The test function should return immediately after
 * calling this. */
void aead_test_skip(const char *reason);
#define AEAD_SKIP(reason) aead_test_skip(reason)

/* ------------------------------------------------------------------ */
/* Auto-registration                                                   */
/* ------------------------------------------------------------------ */

/* C++: a namespace-scope object with a constructor is the portable way to run
 * code before main(). MSVC does not honour .CRT$XCU entries reliably for C++
 * translation units, so the C mechanism is not reused here. */
#if defined(__cplusplus)
struct aead_test_registrar {
    aead_test_registrar(const char *name, aead_test_fn fn)
    {
        (void)aead_test_register(name, fn);
    }
};

#  define AEAD_TEST(name)                                                    \
      static void aead_test_fn_##name(void);                                 \
      namespace {                                                            \
      const aead_test_registrar aead_test_reg_##name(#name,                  \
                                                     aead_test_fn_##name);   \
      }                                                                      \
      static void aead_test_fn_##name(void)

#elif defined(_MSC_VER)
/* MSVC has no __attribute__((constructor)). Placing a function pointer in
 * .CRT$XCU makes the CRT call it before main(). */
#  pragma section(".CRT$XCU", read)
#  define AEAD_TEST_CTOR_(name)                                              \
      static void __cdecl aead_test_ctor_##name(void)                        \
      {                                                                      \
          (void)aead_test_register(#name, aead_test_fn_##name);              \
      }                                                                      \
      __declspec(allocate(".CRT$XCU"))                                       \
      static void (__cdecl *const aead_test_reg_##name)(void) =              \
          aead_test_ctor_##name;
#  define AEAD_TEST(name)                                                    \
      static void aead_test_fn_##name(void);                                 \
      AEAD_TEST_CTOR_(name)                                                  \
      static void aead_test_fn_##name(void)

#else
#  define AEAD_TEST_CTOR_(name)                                              \
      static void aead_test_ctor_##name(void) __attribute__((constructor));  \
      static void aead_test_ctor_##name(void)                                \
      {                                                                      \
          (void)aead_test_register(#name, aead_test_fn_##name);              \
      }
#  define AEAD_TEST(name)                                                    \
      static void aead_test_fn_##name(void);                                 \
      AEAD_TEST_CTOR_(name)                                                  \
      static void aead_test_fn_##name(void)
#endif

/* ------------------------------------------------------------------ */
/* Checks                                                              */
/* ------------------------------------------------------------------ */

#define AEAD_CHECK(cond)                                                     \
    aead_test_check((cond) ? 1 : 0, #cond, __FILE__, __LINE__, NULL)

#define AEAD_CHECK_MSG(cond, msg)                                            \
    aead_test_check((cond) ? 1 : 0, #cond, __FILE__, __LINE__, (msg))

#define AEAD_CHECK_EQ_MEM(actual, expected, len)                             \
    aead_test_check_mem((actual), (expected), (size_t)(len),                 \
                        #actual, #expected, __FILE__, __LINE__)

#define AEAD_CHECK_EQ_U64(actual, expected)                                  \
    aead_test_check_u64((uint64_t)(actual), (uint64_t)(expected),            \
                        #actual, #expected, __FILE__, __LINE__)

#ifdef __cplusplus
}
#endif

#endif /* AEAD_TESTS_HARNESS_RUNNER_H */

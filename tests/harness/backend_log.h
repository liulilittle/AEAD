/*
 * Capture channel for the backend actually selected by the library.
 *
 * The library is expected to call aead_backend_report("aesni") (or similar)
 * once per code path taken, guarded by `#if defined(AEAD_TESTING)`. The
 * harness provides the strong definition of that symbol, so a weak definition
 * inside the library is overridden at link time.
 *
 * On toolchains without weak symbols (MSVC) the library must not define the
 * symbol at all; declaring it `extern` is enough because the harness always
 * links the definition into test executables.
 */
#ifndef AEAD_TESTS_HARNESS_BACKEND_LOG_H
#define AEAD_TESTS_HARNESS_BACKEND_LOG_H

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Maximum length (including NUL) of a recorded backend name. */
#define AEAD_BACKEND_NAME_MAX 48

/* Number of distinct backend names retained. */
#define AEAD_BACKEND_SLOTS 8

/* Strong definition supplied by the harness. */
void aead_backend_report(const char *name);

/* Most recently reported backend name, or NULL when nothing was reported. */
const char *aead_backend_last(void);

/* Number of calls to aead_backend_report() so far. */
unsigned aead_backend_calls(void);

/* Number of distinct names recorded (0..AEAD_BACKEND_SLOTS). */
unsigned aead_backend_distinct_count(void);

/* i-th distinct name in first-seen order, or NULL when out of range. */
const char *aead_backend_distinct(unsigned index);

/* Clear the log (called by the runner before each test). */
void aead_backend_reset(void);

/* ------------------------------------------------------------------ */
/* Library-side helper macros (documented in tests/harness/README.md)   */
/* ------------------------------------------------------------------ */

#if defined(__GNUC__) || defined(__clang__)
#  define AEAD_WEAK __attribute__((weak))
#else
#  define AEAD_WEAK
#endif

/* Emit a backend report only in test builds. */
#if defined(AEAD_TESTING)
#  define AEAD_BACKEND_REPORT(name) aead_backend_report(name)
#else
#  define AEAD_BACKEND_REPORT(name) ((void)0)
#endif

#ifdef __cplusplus
}
#endif

#endif /* AEAD_TESTS_HARNESS_BACKEND_LOG_H */

#include "runner.h"

#include "backend_log.h"
#include "hexio.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define AEAD_TEST_MAX_CASES 256

static aead_test_case g_cases[AEAD_TEST_MAX_CASES];
static int g_case_count;
static int g_registry_overflow;

static const char *g_current_name = "";
static int g_current_failures;
static int g_current_skipped;
static const char *g_skip_reason;

static int g_verbose;
static int g_seed;
static const char *g_forced_backend;

int aead_test_register(const char *name, aead_test_fn fn)
{
    if (g_case_count >= AEAD_TEST_MAX_CASES) {
        g_registry_overflow = 1;
        fprintf(stderr,
                "harness: test registry full (%d entries), '%s' dropped\n",
                AEAD_TEST_MAX_CASES, (name != NULL) ? name : "?");
        return -1;
    }
    g_cases[g_case_count].name = (name != NULL) ? name : "?";
    g_cases[g_case_count].fn = fn;
    g_case_count++;
    return 0;
}

const char *aead_test_name(void)
{
    return g_current_name;
}

int aead_test_failures(void)
{
    return g_current_failures;
}

void aead_test_skip(const char *reason)
{
    g_current_skipped = 1;
    g_skip_reason = (reason != NULL) ? reason : "environment unsupported";
}

const char *aead_test_forced_backend(void)
{
    return g_forced_backend;
}

void aead_test_check(int cond, const char *expr, const char *file, int line,
                     const char *msg)
{
    if (cond) {
        if (g_verbose) {
            printf("  ok   %s:%d %s\n", file, line, expr);
        }
        return;
    }

    g_current_failures++;
    printf("  FAIL %s:%d: %s%s%s\n", file, line, (expr != NULL) ? expr : "?",
           (msg != NULL) ? " -- " : "", (msg != NULL) ? msg : "");
    fflush(stdout);
}

void aead_test_check_mem(const void *actual, const void *expected, size_t len,
                         const char *actual_expr, const char *expected_expr,
                         const char *file, int line)
{
    if (len == 0u || memcmp(actual, expected, len) == 0) {
        if (g_verbose) {
            printf("  ok   %s:%d %s == %s (%lu bytes)\n", file, line,
                   (actual_expr != NULL) ? actual_expr : "?",
                   (expected_expr != NULL) ? expected_expr : "?",
                   (unsigned long)len);
        }
        return;
    }

    g_current_failures++;
    printf("  FAIL %s:%d: %s == %s\n", file, line,
           (actual_expr != NULL) ? actual_expr : "?",
           (expected_expr != NULL) ? expected_expr : "?");
    printf("       len      : %lu\n", (unsigned long)len);
    printf("       actual   : %s\n", aead_hex_trunc_n(actual, len, 64u));
    printf("       expected : %s\n", aead_hex_trunc_n(expected, len, 64u));
    fflush(stdout);
}

void aead_test_check_u64(uint64_t actual, uint64_t expected,
                         const char *actual_expr, const char *expected_expr,
                         const char *file, int line)
{
    if (actual == expected) {
        if (g_verbose) {
            printf("  ok   %s:%d %s == %s (0x%016llx)\n", file, line,
                   (actual_expr != NULL) ? actual_expr : "?",
                   (expected_expr != NULL) ? expected_expr : "?",
                   (unsigned long long)actual);
        }
        return;
    }

    g_current_failures++;
    printf("  FAIL %s:%d: %s == %s\n", file, line,
           (actual_expr != NULL) ? actual_expr : "?",
           (expected_expr != NULL) ? expected_expr : "?");
    printf("       actual   : 0x%016llx\n", (unsigned long long)actual);
    printf("       expected : 0x%016llx\n", (unsigned long long)expected);
    fflush(stdout);
}

static int name_matches(const char *name, const char *filter)
{
    if (filter == NULL || filter[0] == '\0') {
        return 1;
    }
    return strstr(name, filter) != NULL;
}

static void print_usage(const char *argv0)
{
    printf("usage: %s [--filter <substr>] [--verbose] [--list]\n", argv0);
    printf("\n");
    printf("environment:\n");
    printf("  AEAD_FORCE_BACKEND=<name>  forwarded to the library under test\n");
    printf("  AEAD_TEST_SEED=<u64>      seed for the deterministic PRNG\n");
    printf("  AEAD_TEST_VERBOSE=1       same as --verbose\n");
}

int main(int argc, char **argv)
{
    const char *filter = NULL;
    int list_only = 0;
    int i;
    int run = 0;
    int failed = 0;
    int skipped = 0; /* name-filtered out */
    int env_skipped = 0; /* test called AEAD_SKIP at runtime */
    int exit_code;
    const char *env;

    env = getenv("AEAD_TEST_VERBOSE");
    if (env != NULL && env[0] != '\0' && strcmp(env, "0") != 0) {
        g_verbose = 1;
    }

    env = getenv("AEAD_FORCE_BACKEND");
    if (env != NULL && env[0] != '\0') {
        g_forced_backend = env;
    }

    g_seed = 0x5eed1234;
    env = getenv("AEAD_TEST_SEED");
    if (env != NULL && env[0] != '\0') {
        g_seed = (int)strtoul(env, NULL, 0);
    }

    for (i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--filter") == 0 && i + 1 < argc) {
            filter = argv[++i];
        } else if (strncmp(argv[i], "--filter=", 9) == 0) {
            filter = argv[i] + 9;
        } else if (strcmp(argv[i], "--verbose") == 0 ||
                   strcmp(argv[i], "-v") == 0) {
            g_verbose = 1;
        } else if (strcmp(argv[i], "--list") == 0) {
            list_only = 1;
        } else if (strcmp(argv[i], "--help") == 0 ||
                   strcmp(argv[i], "-h") == 0) {
            print_usage(argv[0]);
            return 0;
        } else {
            fprintf(stderr, "harness: unknown argument '%s'\n", argv[i]);
            print_usage(argv[0]);
            return 2;
        }
    }

    if (g_registry_overflow) {
        fprintf(stderr, "harness: registry overflow, aborting\n");
        return 2;
    }

    if (list_only) {
        for (i = 0; i < g_case_count; i++) {
            if (name_matches(g_cases[i].name, filter)) {
                printf("%s\n", g_cases[i].name);
            }
        }
        return 0;
    }

    printf("harness: %d test(s) registered", g_case_count);
    if (g_forced_backend != NULL) {
        printf(", AEAD_FORCE_BACKEND=%s", g_forced_backend);
    }
    printf(", seed=0x%08x\n", (unsigned)g_seed);
    fflush(stdout);

    for (i = 0; i < g_case_count; i++) {
        if (!name_matches(g_cases[i].name, filter)) {
            skipped++;
            continue;
        }

        run++;
        g_current_name = g_cases[i].name;
        g_current_failures = 0;
        g_current_skipped = 0;
        g_skip_reason = NULL;
        aead_backend_reset();

        printf("[ RUN      ] %s\n", g_cases[i].name);
        fflush(stdout);

        g_cases[i].fn();

        if (g_current_skipped) {
            env_skipped++;
            printf("[  SKIPPED ] %s (%s)\n", g_cases[i].name, g_skip_reason);
        } else if (g_verbose) {
            unsigned k;
            printf("  backend calls=%u distinct=%u",
                   aead_backend_calls(), aead_backend_distinct_count());
            for (k = 0; k < aead_backend_distinct_count(); k++) {
                printf(" [%s]", aead_backend_distinct(k));
            }
            printf("\n");
        }

        if (g_current_skipped) {
            /* explicit skip: not a pass, not a failure */
        } else if (g_current_failures == 0) {
            printf("[       OK ] %s\n", g_cases[i].name);
        } else {
            printf("[  FAILED  ] %s (%d failed check(s))\n", g_cases[i].name,
                   g_current_failures);
            failed++;
        }
        fflush(stdout);
    }

    g_current_name = "";

    printf("\nharness: %d run, %d passed, %d failed, %d skipped, %d filtered out\n",
           run, run - failed - env_skipped, failed, env_skipped, skipped);

    /* Two distinct non-pass outcomes must stay distinguishable from a real
     * pass: (1) nothing ran at all (bad filter / empty registry) and (2) a
     * failed check.  An all-skipped run (run>0, every case called AEAD_SKIP)
     * is not a failure: nothing was verified but nothing was falsified. */
    exit_code = (run > 0 && failed == 0) ? 0 : 1;
    if (run == env_skipped && run > 0) {
        printf("harness: all %d test(s) skipped (environment unsupported)\n", run);
    }
    if (run == 0) {
        printf("harness: no test matched the filter\n");
    }
    return exit_code;
}

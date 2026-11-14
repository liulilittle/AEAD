


















































    if (g_affinity_done != 0) {
        return;
    }
    g_affinity_done = 1;

    env = getenv("AEAD_BENCH_CPU");
    if (env != NULL && env[0] != '\0') {
        char *end = NULL;
        long v = strtol(env, &end, 10);

        if (end == env || *end != '\0' || v < 0) {
            fprintf(stderr,
                    "bench: WARN AEAD_BENCH_CPU='%s' is not a valid CPU "
                    "number; using %ld\n",
                    env, want);
        } else {
            want = v;
        }
    }

#if defined(__linux__)
    if (want >= (long)CPU_SETSIZE) {














































































































































































































































































































































































































































































































































                                           127u,   128u,   129u,   1000u,
                                           4096u,  8192u,  65536u, 1048576u };

static size_t g_lengths[64];
static size_t g_length_count;

int bench_parse_opts(int argc, char **argv, bench_opts *o)
 * Parse a decimal integer from an argv token, rejecting a missing number, a
 * generous -- far above any realistic run (the default lengths top out at 1 MiB
 * and the default reps at 9) -- but they turn a typo like `--reps 100000000`
 * or `--lengths 1073741824` from a multi-hour hang into an immediate, named
 * error.  The bench itself has no other guard against an unbounded request.
 * The numbers are chosen so that even the worst legal combination stays inside
 * allow_zero is for --warmup: `--warmup 0` means "no warm-up" and is used by
 * `--lengths 4 MiB` with `--reps 3` over the 16 `modes` algorithms ~ 20 s.
 * 16 MiB was tried and rejected -- it exceeded 90 s with three reps.
static int bench_parse_nonnegative(const char *s, unsigned long *out,
                                   int allow_zero)
#define BENCH_MAX_LENGTH ((unsigned long)4u * 1024u * 1024u)
    memcpy(&g_lengths[0], bench_default_lengths, sizeof(bench_default_lengths));
    g_length_count = sizeof(bench_default_lengths) / sizeof(bench_default_lengths[0]);
 * Parse a decimal integer from an argv token, rejecting a missing number, a
 * non-numeric suffix and a leading '-'.  strtoul alone is not enough: it
 * accepts "-1" (wrapping to ULONG_MAX) and ignores trailing garbage, so
 * `--reps 65536x` silently meant 65536 rounds and hung the bench, while
 * `--reps notanumber` silently became 0.  Returns 0 on success.
    if (end == s || *end != '\0') {
 * allow_zero is for --warmup: `--warmup 0` means "no warm-up" and is used by
 * the bench tests, so 0 is a legal value there (but not for --reps).
 * max is the inclusive upper bound (0 = no bound).
                o->reps = 3u;
static int bench_parse_bounded(const char *s, unsigned long *out,
                               int allow_zero, unsigned long max)
            o->reps = (unsigned)strtoul(a + 7, NULL, 10);
            if (o->reps < 3u) {
                o->reps = 3u;
            }
        } else if (strcmp(a, "--warmup") == 0 && i + 1 < argc) {
            o->warmup_ms = (unsigned)strtoul(argv[++i], NULL, 10);
        } else if (strcmp(a, "--pretty") == 0) {
            o->pretty = 1;
        } else if (strcmp(a, "--no-openssl") == 0) {
            o->use_openssl = 0;
        } else if (strcmp(a, "--no-soft") == 0) {
            o->use_soft = 0;
        } else if (strcmp(a, "--soft") == 0) {
            /* Digest-only: bench_digests_main sets AEAD_DIGEST_BACKEND=soft
             * before the first digest operation; accepted here so one option
             * parser serves every suite. */
        } else if (strcmp(a, "--lengths") == 0 && i + 1 < argc) {
            const char *p = argv[++i];
            size_t n = 0u;

            while (*p != '\0' && n < 64u) {
                char *end = NULL;
                unsigned long v = strtoul(p, &end, 10);

                g_lengths[n++] = (size_t)v;
                if (end == p) {
                    break;
                }
                p = end;
                if (*p == ',') {
                    p++;
                }










                fprintf(stderr,
                        "error: --warmup needs a positive integer, got '%s'\n",
                        argv[i]);
                o->reps = 3u;
            }
        } else if (strcmp(a, "--warmup") == 0 && i + 1 < argc) {
            if (bench_parse_nonnegative(argv[++i], &v, 0) != 0) {
                fprintf(stderr,
                        "error: --warmup needs a positive integer, got '%s'\n",
                        argv[i]);
        } else if (strcmp(a, "--no-soft") == 0) {
            o->use_soft = 0;
        } else if (strcmp(a, "--soft") == 0) {
            /* Digest-only: bench_digests_main sets AEAD_DIGEST_BACKEND=soft
             * before the first digest operation; accepted here so one option
             * parser serves every suite. */
        } else if (strcmp(a, "--lengths") == 0 && i + 1 < argc) {
            const char *p = argv[++i];
            size_t n = 0u;

            while (*p != '\0' && n < 64u) {
                char *end = NULL;
                unsigned long v = strtoul(p, &end, 10);

                g_lengths[n++] = (size_t)v;
                if (end == p) {
                    break;
                }
                p = end;
                if (*p == ',') {
                    p++;
                }
        } else if (strcmp(a, "--no-soft") == 0) {
            g_length_count = n;
        } else if (strcmp(a, "--soft") == 0) {
            /* Digest-only: bench_digests_main sets AEAD_DIGEST_BACKEND=soft
             * before the first digest operation; accepted here so one option
            fprintf(stderr, "error: unknown option '%s'\n", a);
        } else if (strcmp(a, "--lengths") == 0 && i + 1 < argc) {
            const char *p = argv[++i];
            size_t n = 0u;
    return 0;
            while (*p != '\0' && n < 64u) {
                char *end = NULL;

                /* "64x" used to parse as 64 and silently drop the "x"; a
                 * non-numeric token used to stop the list silently.  Both
                 * hide typos, so reject them and name the whole list. */
                if (*p == '-') {
                    fprintf(stderr,
                            "error: --lengths needs comma-separated positive "
                            "integers, got '%s'\n", argv[i]);
                    return 2;
                }
                v = strtoul(p, &end, 10);
                if (end == p) {
                    fprintf(stderr,
                            "error: --lengths needs comma-separated positive "
                            "integers, got '%s'\n", argv[i]);
                    return 2;
                }
                g_lengths[n++] = (size_t)v;
                p = end;
                if (*p == ',') {
                    p++;
                } else if (*p != '\0') {
                    fprintf(stderr,
                            "error: --lengths needs comma-separated positive "











                    fprintf(stderr,
                            "error: --lengths needs comma-separated positive "
                            "integers, got '%s'\n", argv[i]);
                    return 2;
                }
            }
            if (n == 0u) {
                fprintf(stderr,
                        "error: --lengths needs at least one length\n");
                return 2;
            }
            g_length_count = n;
            o->lengths = g_lengths;
            o->length_count = n;
        } else {
            fprintf(stderr, "error: unknown option '%s'\n", a);
            return 2;
        }
    }
    return 0;
}

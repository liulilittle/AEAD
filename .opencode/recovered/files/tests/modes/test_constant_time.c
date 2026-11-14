/*
 * test_constant_time.c -- measure the constant-time claims the documentation
 * makes, instead of asserting them.
 *
 * docs/guide/security.en.md publishes a table of operations whose running time
 * "depends only on len" / "is constant time with respect to the padding
 * contents" / "constant time" (tag compare, XTS key equality, ML-KEM implicit
 * rejection).  Until this file there was no measurement behind ANY of them:
 * tests/soft/test_core_utils.c only checks aead_ct_memcmp's POLARITY (that it
 * returns 0/1 correctly).  A polarity test passes with `return memcmp(a,b,len)`
 * -- a completely variable-time implementation.
 *
 * METHOD (dudect, Reparaz et al. 2017).  Two input classes are timed
 * alternately and compared with Welch's t-test:
 *
 *     t = (mean_a - mean_b) / sqrt(var_a/n_a + var_b/n_b)
 *
 * |t| < 4.5 means the distributions are not distinguishable at this sample
 * size.  The test compares t^2 against 4.5^2, so no sqrt() and no -lm.
 *
 * The crucial part is the NEGATIVE CONTROL: the same harness is run against a
 * deliberately variable-time function (early-exit memcmp) and MUST report a
 * leak.  Without that, "no leak detected" could just mean the measurement is
 * broken.
 *
 * WHY CYCLES AND NOT WALL CLOCK: TSC/CNTVCT differencing around a short
 * operation has far less noise than clock_gettime, and this project already
 * uses it for benchmarks (tests/harness/hexio.c aead_cycles_now).
 *
 * LIMITS, stated rather than hidden.  A statistical test can only FAIL to
 * detect a leak, never prove one absent.  A cache-timing leak needs the
 * victim's cache line to be evicted between the two classes, which does not
 * happen reliably inside one process; this test therefore catches
 * BRANCH-DEPENDENT leaks (which is what the source-level claims are about) and
 * is explicitly NOT a claim about cross-core cache attacks.
 *
 * Copyright waived (CC0-1.0).
 */
#include "runner.h"
#include "hexio.h"

#include "aead/aead.h"
#include "aead/aead_modes.h"

#include <stdio.h>
#include <string.h>

/* ------------------------------------------------------------------ */
/* Welch's t-test accumulator (t^2 form, no sqrt)                      */
/* ------------------------------------------------------------------ */

#define CT_SAMPLES 4000u
#define CT_INNER 10u
#define CT_THRESHOLD_SQ (4.5 * 4.5)

/*
 * DECISION RULE: majority over independent rounds, not a single t.
 *
 * A single Welch t over one long run is not robust when the machine is busy.
 * Measured with four competing CPU-bound loops, ten consecutive runs of the
 * `aead_ct_memcmp` case produced t^2 values of 0.76, 1.52, 0.75, 0.62, 0.79,
 * 1.09, 0.38, 0.02, 0.07 and 0.16 -- but two runs crossed the 20.25 threshold
 * (39.65 and 23.08) and failed the test.  The library was not leaking: the
 * mean difference flipped sign between runs, which a real leak cannot do.  The
 * contamination is a preemption landing inside one class's window, which a
 * single long run cannot average out because the min-of-N estimator deliberately
 * keeps the LOWEST sample.
 *
 * The fix is dudect's own repetition rule: run CT_ROUNDS independent rounds and
 * declare a leak only if a MAJORITY of rounds agree.  A genuine branch leak
 * reproduces in essentially every round; scheduler noise is independent between
 * rounds and rarely survives a majority vote.  The 4.5 threshold is unchanged,
 * so a real leak is still caught.
 */
#define CT_ROUNDS 5u

typedef struct {
    double n;
    double mean;
    double m2;
} ct_stats;

static void ct_stats_add(ct_stats *s, double v)
{
    double delta;

    s->n += 1.0;
    delta = v - s->mean;
    s->mean += delta / s->n;
    s->m2 += delta * (v - s->mean);
}

static double ct_stats_variance(const ct_stats *s)
{
    if (s->n < 2.0) {
        return 0.0;
    }
    return s->m2 / (s->n - 1.0);
}

/* 1 when the two classes ARE statistically distinguishable. */
/*
 * t^2 for one round.  Kept separate from ct_leaks() so the round functions can
 * PRINT the value they based their verdict on: a bare "0/5 rounds flagged" hides
 * whether the margin was 0.1 or 19.
 */
static double ct_t2(const ct_stats *a, const ct_stats *b)
{
    double va = ct_stats_variance(a);
    double vb = ct_stats_variance(b);
    double num = a->mean - b->mean;
    double denom = va / a->n + vb / b->n;

    return (denom > 0.0) ? (num * num) / denom : 0.0;
}

static int ct_leaks(const ct_stats *a, const ct_stats *b)
{
    double va = ct_stats_variance(a);
    double vb = ct_stats_variance(b);
    double num;
    double denom;

    num = a->mean - b->mean;
    num = num * num;
    denom = va / a->n + vb / b->n;
    if (denom <= 0.0) {
        return 0;
    }
    return (num / denom) >= CT_THRESHOLD_SQ ? 1 : 0;
}

/*
 * TRAP 5: COLD-START COST LANDS ON WHICHEVER CASE RUNS FIRST.
 *
 * Measured on the SAME binary, back to back: the `aead_ct_memcmp` case reported
 * t^2 = 12.20, 6.45, 7.47, 6.59, 5.96 on its first execution, then 0.03, 0.04,
 * 0.18, 1.00, 0.01 on its second.  The difference is not the library: the first
 * execution pays page faults for the buffers and I-cache fill for the timed
 * function, and the min-of-N estimator captures that once as a low first sample.
 *
 * The self-vs-self control absorbs this for ITSELF, but not for the cases that
 * run after it.  Each case therefore discards one warm-up round before the
 * rounds that count.  This is the same reason a benchmark harness warms up.
 */
typedef int (*ct_round_fn)(void);

static void ct_warm_up(ct_round_fn round_fn)
{
    (void)round_fn();
}

/*
 * Multi-round driver: run `round_fn` CT_ROUNDS times, each round producing one
 * leak/no-leak verdict, and return 1 only when a MAJORITY say "leak".
 *
 * Majority voting is what makes the verdict robust under load; see the
 * CT_ROUNDS comment.
 */

static int ct_majority_leak(ct_round_fn round_fn, const char *what)
{
    unsigned r;
    unsigned leaks = 0;

    for (r = 0; r < CT_ROUNDS; r++) {
        if (round_fn()) {
            leaks++;
        }
    }
    printf("  %-22s %u/%u rounds flagged\n", what, leaks, (unsigned)CT_ROUNDS);
    return (leaks * 2u > CT_ROUNDS) ? 1 : 0;
}

/* Cycle counter present?  Without it every measurement is 0 and the case would
 * "pass" for the wrong reason, so it bails out instead. */
static int ct_can_measure(void)
{
    if (aead_cycles_available()) {
        return 1;
    }
    printf("  NOTE: no cycle counter on this target; measurement skipped\n");
    return 0;
}

/* ------------------------------------------------------------------ */
/* Measurement hygiene                                                  */
/* ------------------------------------------------------------------ */

#define CT_BUF 64u

/*
 * TRAP 1: LOOP-INVARIANT HOISTING.
 *
 * With constant inputs the compiler proved the call loop-invariant and HOISTED
 * it out of the measurement loop, so the timed region contained only two rdtsc
 * reads.  Measured before this barrier: aead_ct_memcmp reported means of 2.9
 * and 1.8 cycles -- far too small to be a 64-byte comparison with a loop in it.
 * The barrier makes the pointer opaque to the optimiser, so the call must be
 * re-executed and must re-read memory every iteration, as a real caller's would.
 *
 * The same rule as the benchmark harness: a measurement whose work was optimised
 * away is not a measurement.
 */
#if defined(__GNUC__) || defined(__clang__)
#  define CT_OPAQUE(p) __asm__ __volatile__("" : "+r"(p) : : "memory")
#elif defined(_MSC_VER)
#  include <intrin.h>
#  define CT_OPAQUE(p) _ReadWriteBarrier()
#else
#  define CT_OPAQUE(p) ((void)(p))
#endif

/*
 * TRAP 2: A NON-SERIALISING TIMESTAMP IS USELESS FOR SHORT OPERATIONS.
 *
 * tests/harness/hexio.c aead_cycles_now() uses a bare RDTSC without LFENCE and
 * its header says so ("not serializing; fine for relative measurements").  That
 * is true when the timed region is milliseconds of work, and FALSE here: the
 * out-of-order engine is free to move the two RDTSC reads across the call, so
 * the measured delta is dominated by reorder noise rather than by the call.
 * Measured before this timer: a 64-byte comparison reported a mean of 2.0 cycles
 * -- less than a single function call -- and the per-run mean drifted between
 * 2.0 and 14.9, which is a timer measuring itself.
 *
 * LFENCE before each read orders it against the preceding instructions, so the
 * delta brackets the work.  bench_ossl.c already uses the same fence; the
 * difference is that a constant-time test cannot tolerate the slop a throughput
 * benchmark averages away.
 */
static uint64_t ct_cycles(void)
{
#if defined(__x86_64__) || defined(_M_X64) || defined(__i386__) || \
    defined(_M_IX86)
#  if defined(_MSC_VER)
    _mm_lfence();
    return (uint64_t)__rdtsc();
#  else
    uint32_t lo;
    uint32_t hi;

    __asm__ __volatile__("lfence\n\trdtsc" : "=a"(lo), "=d"(hi) :: "memory");
    return ((uint64_t)hi << 32) | (uint64_t)lo;
#  endif
#elif defined(__aarch64__) || defined(_M_ARM64)
    uint64_t v;

    __asm__ __volatile__("isb\n\tmrs %0, cntvct_el0" : "=r"(v));
    return v;
#else
    return aead_cycles_now();
#endif
}

/*
 * TRAP 3: RESOLUTION.
 *
 * One aead_ct_memcmp call over 64 bytes costs about 14 cycles, while the
 * serialising timestamp itself costs about 25.  Measuring a 14-cycle operation
 * through a 25-cycle instrument makes integer quantisation the dominant error
 * term: a single observation is a small integer, so the sample variance collapses
 * and Welch's t becomes hypersensitive to sub-cycle differences that are pure
 * code-placement noise.  Observed before batching: identical means (25.2 vs
 * 25.2) in one run and t^2 = 22 in another, with the SIGN of the tiny difference
 * flipping between runs.  A real leak does not change direction.
 *
 * Each observation therefore times CT_BATCH consecutive calls and divides by the
 * batch size.  The fixed timer overhead is amortised (25 + 64*14 cycles instead
 * of 25 + 14), observations are no longer quantised to whole cycles, and a
 * genuine constant-time property has to appear as a consistent per-call
 * difference rather than as quantisation noise.
 */
#define CT_BATCH 64u

/*
 * TRAP 4: POSITION BIAS.
 *
 * A fixed A-then-B order inside each inner iteration gives the A slot and the B
 * slot different code positions: the first call in a pair sees a different
 * branch-predictor and store-buffer state from the second.  That systematic
 * difference accumulates in the same direction across every sample instead of
 * cancelling.
 *
 * The control that exposed it: measuring the SAME array against ITSELF (same
 * pointer, same bytes, so the two classes are literally identical) still
 * reported t^2 = 36.29.  Comparing a thing with itself cannot differ; therefore
 * the harness -- not the library -- produced that signal.
 *
 * dudect's answer is to randomize which class occupies the first slot of each
 * iteration, so the position effect is split evenly between the two accumulators
 * and cancels in expectation.  The PRNG is seeded identically per run so a
 * failure is reproducible.
 */
static uint32_t ct_rng_state = 0x9e3779b9u;

static uint32_t ct_rng_next(void)
{
    uint32_t x = ct_rng_state;

    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    ct_rng_state = x;
    return x;
}

static int ct_swap_first(void)
{
    return (int)(ct_rng_next() & 1u);
}

/* ------------------------------------------------------------------ */
/* Negative control: a function that MUST be detected                  */
/* ------------------------------------------------------------------ */

/*
 * A textbook variable-time comparison: returns at the first differing byte.
 * Class "near" differs at the last index, class "far" at index 0, so one class
 * walks the whole buffer and the other returns immediately.
 */
static int leaky_memcmp_early_exit(const uint8_t *a, const uint8_t *b, size_t n)
{
    size_t i;

    for (i = 0; i < n; i++) {
        if (a[i] != b[i]) {
            return 1;
        }
    }
    return 0;
}

static uint8_t g_neg_base[CT_BUF];
static uint8_t g_neg_near[CT_BUF];
static uint8_t g_neg_far[CT_BUF];

static int neg_control_round(void)
{
    ct_stats sa;
    ct_stats sb;
    unsigned i;
    unsigned k;
    unsigned b;
    int sink = 0;
    const uint8_t *pb;
    const uint8_t *p1;

    memset(&sa, 0, sizeof(sa));
    memset(&sb, 0, sizeof(sb));

    for (i = 0; i < CT_SAMPLES; i++) {
        uint64_t best_a = UINT64_MAX;
        uint64_t best_b = UINT64_MAX;

        for (k = 0; k < CT_INNER; k++) {
            uint64_t t0;
            uint64_t t1;
            uint64_t da;
            uint64_t db;

            if (ct_swap_first()) {
                pb = g_neg_base;
                p1 = g_neg_near;
                CT_OPAQUE(pb);
                CT_OPAQUE(p1);
                t0 = ct_cycles();
                for (b = 0; b < CT_BATCH; b++) {
                    sink |= leaky_memcmp_early_exit(pb, p1, CT_BUF);
                }
                t1 = ct_cycles();
                da = t1 - t0;

                pb = g_neg_base;
                p1 = g_neg_far;
                CT_OPAQUE(pb);
                CT_OPAQUE(p1);
                t0 = ct_cycles();
                for (b = 0; b < CT_BATCH; b++) {
                    sink |= leaky_memcmp_early_exit(pb, p1, CT_BUF);
                }
                t1 = ct_cycles();
                db = t1 - t0;
            } else {
                pb = g_neg_base;
                p1 = g_neg_far;
                CT_OPAQUE(pb);
                CT_OPAQUE(p1);
                t0 = ct_cycles();
                for (b = 0; b < CT_BATCH; b++) {
                    sink |= leaky_memcmp_early_exit(pb, p1, CT_BUF);
                }
                t1 = ct_cycles();
                db = t1 - t0;

                pb = g_neg_base;
                p1 = g_neg_near;
                CT_OPAQUE(pb);
                CT_OPAQUE(p1);
                t0 = ct_cycles();
                for (b = 0; b < CT_BATCH; b++) {
                    sink |= leaky_memcmp_early_exit(pb, p1, CT_BUF);
                }
                t1 = ct_cycles();
                da = t1 - t0;
            }
            if (da < best_a) {
                best_a = da;
            }
            if (db < best_b) {
                best_b = db;
            }
        }
        ct_stats_add(&sa, (double)best_a / (double)CT_BATCH);
        ct_stats_add(&sb, (double)best_b / (double)CT_BATCH);
    }

    if (sink == 0) {
        /* The comparison always differs, so this cannot happen; if it does the
         * round is not measuring what it claims. */
        return 0;
    }
    printf("      round: mean=%6.1f/%6.1f  t2=%7.2f\n",
           sa.mean, sb.mean, ct_t2(&sa, &sb));
    return ct_leaks(&sa, &sb);
}

AEAD_TEST(negative_control_detects_variable_time)
{
    if (!ct_can_measure()) {
        return;
    }

    memset(g_neg_base, 0x33, sizeof(g_neg_base));
    memcpy(g_neg_near, g_neg_base, sizeof(g_neg_base));
    memcpy(g_neg_far, g_neg_base, sizeof(g_neg_base));
    g_neg_near[CT_BUF - 1u] ^= 0xFFu;   /* differs last  -> slow */
    g_neg_far[0] ^= 0xFFu;              /* differs first -> fast */

    ct_warm_up(neg_control_round);
    AEAD_CHECK_MSG(ct_majority_leak(neg_control_round, "negative control") == 1,
                   "the harness must flag an early-exit comparison as "
                   "variable time; if this fails the measurements below prove "
                   "nothing");
}

/* ------------------------------------------------------------------ */
/* Harness self-check: the same buffer against itself                  */
/* ------------------------------------------------------------------ */

/*
 * This is the control that exposed the position bias (TRAP 4).  Keeping it as a
 * permanent case means the harness cannot silently regress into producing
 * phantom differences, and it gives a calibrated noise floor under the CURRENT
 * build's instrumentation.  It runs FIRST among the measurement cases, so a
 * later claim failure can be read against a freshly measured floor.
 *
 * It also absorbs the process's cold-start cost (page faults, I-cache fill on
 * the first execution of the timed function), which otherwise lands on whichever
 * case happens to run first.
 */
static uint8_t g_self_buf[CT_BUF];

/*
 * SP219: one timed batch of the self-comparison.
 *
 * Extracted so the two slots keep identical work but can be given to the
 * measurement in either order.  The two slots used to be written out inline,
 * with the A block always executing first; on the clang build the slot that
 * ran SECOND was systematically slower (0.6%, every round: mean 18.3/18.5,
 * 17.3/17.4, 17.0/17.1), so the self-control fired on a healthy build.  The
 * bias is in the measuring sequence, not in aead_ct_memcmp, so the fix is to
 * alternate which slot is measured first -- not to widen the threshold.
 *
 * The pointer still goes through CT_OPAQUE (trap 1) so the optimiser cannot
 * hoist the call out of the timed region.
 */
static uint64_t ct_time_self_batch(int *sink)
        uint64_t best_a = UINT64_MAX;
        uint64_t best_b = UINT64_MAX;
    const uint8_t *p1 = g_self_buf;
        for (k = 0; k < CT_INNER; k++) {
            uint64_t t0;
            uint64_t t1;
            uint64_t da;
            uint64_t db;
    CT_OPAQUE(p1);
            /* Both slots use the SAME pointer and the SAME bytes. */
    for (b = 0; b < CT_BATCH; b++) {
        *sink |= aead_ct_memcmp(pb, p1, CT_BUF);
            CT_OPAQUE(pb);
            CT_OPAQUE(p1);
            t0 = ct_cycles();
            for (b = 0; b < CT_BATCH; b++) {
                sink |= aead_ct_memcmp(pb, p1, CT_BUF);
static int self_round(void)
            t1 = ct_cycles();
            da = t1 - t0;
    ct_stats sb;
            pb = g_self_buf;
            p1 = g_self_buf;
            CT_OPAQUE(pb);
            CT_OPAQUE(p1);
    memset(&sa, 0, sizeof(sa));
            for (b = 0; b < CT_BATCH; b++) {
                sink |= aead_ct_memcmp(pb, p1, CT_BUF);
    for (i = 0; i < CT_SAMPLES; i++) {
        uint64_t best_a = UINT64_MAX;
        uint64_t best_b = UINT64_MAX;
    for (i = 0; i < CT_SAMPLES; i++) {
        for (k = 0; k < CT_INNER; k++) {
        uint64_t best_b = UINT64_MAX;
            uint64_t second;
        for (k = 0; k < CT_INNER; k++) {
                best_b = db;
            }
            /*
             * Both slots use the SAME pointer and the SAME bytes, so the only
             * difference between them is which one the CPU ran first.  Swap
             * that on every other iteration: the slot measured second carries
             * a small systematic penalty, and letting each slot be "second"
             * half the time cancels it.  CT_INNER is even, so both slots get
             * the same number of first and second positions.
        return 1;   /* force the assertion below to fire */
            first = ct_time_self_batch(&sink);
    printf("      round: mean=%6.1f/%6.1f  t2=%7.2f\n",
           sa.mean, sb.mean, ct_t2(&sa, &sb));
            db = (k & 1u) ? first : second;

            if (da < best_a) {
                best_a = da;
            }
            if (db < best_b) {
                best_b = db;
            }
        }
        ct_stats_add(&sa, (double)best_a / (double)CT_BATCH);
        ct_stats_add(&sb, (double)best_b / (double)CT_BATCH);
    }

    /* Identical buffers: aead_ct_memcmp must return 0. */
    if (sink != 0) {
        return 1;   /* force the assertion below to fire */
    }
    printf("      round: mean=%6.1f/%6.1f  t2=%7.2f\n",
           sa.mean, sb.mean, ct_t2(&sa, &sb));
    return ct_leaks(&sa, &sb);
}

AEAD_TEST(harness_self_comparison_is_clean)
{
    if (!ct_can_measure()) {
        return;
    }

    memset(g_self_buf, 0xa7, sizeof(g_self_buf));

    ct_warm_up(self_round);
    AEAD_CHECK_MSG(ct_majority_leak(self_round, "self-vs-self (control)") == 0,
                   "the harness must not report a difference between two "
                   "measurements of the SAME buffer; if this fails, every "
                   "other result in this file is suspect");
}

/* ------------------------------------------------------------------ */
/* Claim 1: aead_ct_memcmp                                             */
/* ------------------------------------------------------------------ */

/*
 * Same lesson as the pkcs7 fixture below: the two classes must differ ONLY in
 * their contents, so they must live at the SAME address.  With two separate
 * statics (g_ct_near / g_ct_far) the comparison also measured the address
 * difference, and a per-process placement offset showed up as an intermittent
 * 5/5 "leak" (1 run in 30).  `g_ct_base` stays fixed; `g_ct_var` is rewritten
 * before each class, so any address-dependent bias is identical for both.
 */
static uint8_t g_ct_base[CT_BUF];
static uint8_t g_ct_var[CT_BUF];
static uint8_t g_ct_img[2][CT_BUF];
/*
 * Single staging source.  Both classes time a copy whose SOURCE ADDRESS is this
 * buffer, so the memcpy cost inside the timed region cannot differ between them.
 * The image selection happens before the timestamp, outside the measurement.
 */
static uint8_t g_ct_src[CT_BUF];

/*
 * Copy the whole buffer from a pre-built image rather than memset + one byte
 * store.  A single-byte store at a different offset leaves the store buffer in
 * a different state for each class, and store-to-load forwarding then makes the
 * FIRST timed iteration cheaper for one class than the other.  Measured on the
 * pkcs7 case in the -O3 build: memset+byte-store gave a sign-consistent
 * 0.1 cycle difference in 12 of 20 runs (7 exact ties, 0 positive), while a
 * full-width copy from two constant images gave EXACT ties in 19 of 19 with
 * t2 <= 0.41.  So that difference was the fill's, not the library's.
 */
/*
 * Fill the variable buffer with the requested class.
 *
 * Two copies, on purpose.  The first stages the class image into a shared
 * buffer; the second writes the variable buffer from that shared buffer, so the
 * STORE STATE the timed loop inherits was produced by a copy from ONE address
 * for both classes.  Only the bytes differ.
 *
 * Before this, the single copy read from g_ct_img[0] or g_ct_img[1] -- two
 * different source addresses -- and that difference alone produced t2 = 130
 * between two classes holding IDENTICAL bytes.  See the comment above
 * g_ct_src.
 */
static void ct_var_fill(int far)
{
    memcpy(g_ct_src, g_ct_img[far ? 1 : 0], CT_BUF);
    CT_OPAQUE(g_ct_src[0]);
    memcpy(g_ct_var, g_ct_src, CT_BUF);
    CT_OPAQUE(g_ct_var[0]);
}

static int ct_memcmp_round(void)
{
    ct_stats sa;
    ct_stats sb;
    unsigned i;
    unsigned k;
    unsigned b;
    int sink = 0;
    const uint8_t *pb;
    const uint8_t *p1;

    memset(&sa, 0, sizeof(sa));
    memset(&sb, 0, sizeof(sb));

    for (i = 0; i < CT_SAMPLES; i++) {
        uint64_t best_a = UINT64_MAX;
        uint64_t best_b = UINT64_MAX;

        for (k = 0; k < CT_INNER; k++) {
            uint64_t t0;
            uint64_t t1;
            uint64_t da;
            uint64_t db;

            /* The fill is outside the timed region and costs the same for both
             * classes; only the byte the timed loop reads differs. */
            if (ct_swap_first()) {
                ct_var_fill(0);
                pb = g_ct_base;
                p1 = g_ct_var;
                CT_OPAQUE(pb);
                CT_OPAQUE(p1);
                t0 = ct_cycles();
                for (b = 0; b < CT_BATCH; b++) {
                    sink |= aead_ct_memcmp(pb, p1, CT_BUF);
                }
                t1 = ct_cycles();
                da = t1 - t0;

                ct_var_fill(1);
                pb = g_ct_base;
                p1 = g_ct_var;
                CT_OPAQUE(pb);
                CT_OPAQUE(p1);
                t0 = ct_cycles();
                for (b = 0; b < CT_BATCH; b++) {
                    sink |= aead_ct_memcmp(pb, p1, CT_BUF);
                }
                t1 = ct_cycles();
                db = t1 - t0;
            } else {
                ct_var_fill(1);
                pb = g_ct_base;
                p1 = g_ct_var;
                CT_OPAQUE(pb);
                CT_OPAQUE(p1);
                t0 = ct_cycles();
                for (b = 0; b < CT_BATCH; b++) {
                    sink |= aead_ct_memcmp(pb, p1, CT_BUF);
                }
                t1 = ct_cycles();
                db = t1 - t0;

                ct_var_fill(0);
                pb = g_ct_base;
                p1 = g_ct_var;
                CT_OPAQUE(pb);
                CT_OPAQUE(p1);
                t0 = ct_cycles();
                for (b = 0; b < CT_BATCH; b++) {
                    sink |= aead_ct_memcmp(pb, p1, CT_BUF);
                }
                t1 = ct_cycles();
                da = t1 - t0;
            }
            if (da < best_a) {
                best_a = da;
            }
            if (db < best_b) {
                best_b = db;
            }
        }
        ct_stats_add(&sa, (double)best_a / (double)CT_BATCH);
        ct_stats_add(&sb, (double)best_b / (double)CT_BATCH);
    }

    if (sink == 0) {
        return 1;
    }
    printf("      round: mean=%6.1f/%6.1f  t2=%7.2f\n",
           sa.mean, sb.mean, ct_t2(&sa, &sb));
    return ct_leaks(&sa, &sb);
}

AEAD_TEST(ct_memcmp_is_constant_time)
{
    if (!ct_can_measure()) {
        return;
    }

    memset(g_ct_base, 0x5a, sizeof(g_ct_base));
    memset(g_ct_img[0], 0x5a, sizeof(g_ct_img[0]));
    memset(g_ct_img[1], 0x5a, sizeof(g_ct_img[1]));
    g_ct_img[0][CT_BUF - 1u] ^= 0xFFu;   /* differs last  */
    g_ct_img[1][0] ^= 0xFFu;             /* differs first */
    ct_var_fill(0);
    ct_var_fill(1);

    /* "running time depends only on len" (security.en.md). */
    ct_warm_up(ct_memcmp_round);
    AEAD_CHECK_MSG(ct_majority_leak(ct_memcmp_round, "aead_ct_memcmp") == 0,
                   "aead_ct_memcmp must not depend on WHERE the buffers differ");
}

/* ------------------------------------------------------------------ */
/* Claim 2: aead_pkcs7_unpad                                           */
/* ------------------------------------------------------------------ */

/*
 * BOTH classes are invalid, and they differ only in WHERE the pad is wrong.
 * That is the property the documentation claims: "constant time with respect to
 * the padding CONTENTS".
 *
 * An earlier version compared a VALID pad against an INVALID one.  That is the
 * wrong comparison: any function must branch once to report success vs failure,
 * so it measured the result branch (0.7 cycles/call, t^2 = 1583) rather than the
 * leak of interest.  Everyone accepts the result branch; what must be constant
 * is the amount of work done before it.
 *
 * Pad length 8 in both.  Class A corrupts byte 8, which stream_pad_ok's loop
 * reaches on its EIGHTH iteration; class B corrupts byte 14, reached on its
 * SECOND.  An early-exit implementation returns ~6 iterations sooner for B,
 * which is exactly what this test must catch.
 */
/*
 * ONE buffer, two contents.
 *
 * The two classes are "the bad pad byte is EARLY" (byte 8) and "... is LATE"
 * (byte 14).  Using two distinct static buffers made the comparison depend on
 * their addresses as well as their contents: a ~1 cycle offset that followed
 * the PROCESS (ASLR / code placement) rather than the data showed up in about
 * one run in fifteen as a 5/5 "leak" (t2 60-80, mean 103.5 vs 104.7).
 *
 * That it was never data-dependent is measurable, not a guess: swapping the
 * corruption between the two buffers leaves the sign of (early - late) random
 * in BOTH variants (variant A: 10 positive / 10 negative, variant B: 7 / 13
 * over 20 interleaved runs).  A real leak would keep one sign, because the sign
 * would be a property of the DATA; a placement bias would follow the BUFFER and
 * flip with the swap.  Neither happened -- so the effect is a per-process
 * offset, and the fix is to remove the address difference instead of loosening
 * the threshold.
 *
 * Both classes now use the SAME address and differ only in the byte written to
 * it, so any address-dependent bias cancels exactly.  Detection power is
 * unchanged: a data-dependent branch still shows up, and the red proof for this
 * harness change mutates aead_pkcs7_unpad into an early-exit and requires 5/5.
 */
static uint8_t g_pad[16];
static uint8_t g_pad_img[2][16];

/* Full-width copy from a pre-built image; see the note on ct_var_fill for why a
 * memset + single-byte store is not good enough here. */
static void pkcs7_fill(int late)
{
    memcpy(g_pad, g_pad_img[late ? 1 : 0], sizeof(g_pad));
    CT_OPAQUE(g_pad[0]);
}

static int pkcs7_round(void)
{
    ct_stats sa;
    ct_stats sb;
    unsigned i;
    unsigned k;
    unsigned b;
    size_t out_len = 0;
    aead_status st_early = AEAD_OK;
    aead_status st_late = AEAD_OK;
    const uint8_t *pb;
    size_t *pl;

    memset(&sa, 0, sizeof(sa));
    memset(&sb, 0, sizeof(sb));

    for (i = 0; i < CT_SAMPLES; i++) {
        uint64_t best_a = UINT64_MAX;
        uint64_t best_b = UINT64_MAX;

        for (k = 0; k < CT_INNER; k++) {
            uint64_t t0;
            uint64_t t1;
            uint64_t da;
            uint64_t db;

            /*
             * The fill happens BEFORE t0 and is identical in cost for both
             * classes, so it cannot bias the measurement; what differs is only
             * the byte the timed loop reads.
             */
            if (ct_swap_first()) {
                pkcs7_fill(0);
                pb = g_pad;
                pl = &out_len;
                CT_OPAQUE(pb);
                CT_OPAQUE(pl);
                t0 = ct_cycles();
                for (b = 0; b < CT_BATCH; b++) {
                    st_early = aead_pkcs7_unpad(pb, sizeof(g_pad), pl);
                }
                t1 = ct_cycles();
                da = t1 - t0;

                pkcs7_fill(1);
                pb = g_pad;
                pl = &out_len;
                CT_OPAQUE(pb);
                CT_OPAQUE(pl);
                t0 = ct_cycles();
                for (b = 0; b < CT_BATCH; b++) {
                    st_late = aead_pkcs7_unpad(pb, sizeof(g_pad), pl);
                }
                t1 = ct_cycles();
                db = t1 - t0;
            } else {
                pkcs7_fill(1);
                pb = g_pad;
                pl = &out_len;
                CT_OPAQUE(pb);
                CT_OPAQUE(pl);
                t0 = ct_cycles();
                for (b = 0; b < CT_BATCH; b++) {
                    st_late = aead_pkcs7_unpad(pb, sizeof(g_pad), pl);
                }
                t1 = ct_cycles();
                db = t1 - t0;

                pkcs7_fill(0);
                pb = g_pad;
                pl = &out_len;
                CT_OPAQUE(pb);
                CT_OPAQUE(pl);
                t0 = ct_cycles();
                for (b = 0; b < CT_BATCH; b++) {
                    st_early = aead_pkcs7_unpad(pb, sizeof(g_pad), pl);
                }
                t1 = ct_cycles();
                da = t1 - t0;
            }
            if (da < best_a) {
                best_a = da;
            }
            if (db < best_b) {
                best_b = db;
            }
        }
        ct_stats_add(&sa, (double)best_a / (double)CT_BATCH);
        ct_stats_add(&sb, (double)best_b / (double)CT_BATCH);
    }

    /* Both pads are invalid; anything else means the round is not measuring
     * the failure path at all. */
    if (st_early != AEAD_ERR_AUTH_FAILED || st_late != AEAD_ERR_AUTH_FAILED) {
        return 1;
    }
    printf("      round: mean=%6.1f/%6.1f  t2=%7.2f\n",
           sa.mean, sb.mean, ct_t2(&sa, &sb));
    return ct_leaks(&sa, &sb);
}

AEAD_TEST(pkcs7_unpad_is_constant_time)
{
    if (!ct_can_measure()) {
        return;
    }

    memset(g_pad_img[0], 0x08, sizeof(g_pad_img[0]));
    memset(g_pad_img[1], 0x08, sizeof(g_pad_img[1]));
    g_pad_img[0][8] ^= 0xFFu;    /* bad pad byte early */
    g_pad_img[1][14] ^= 0xFFu;   /* bad pad byte late  */
    pkcs7_fill(0);
    pkcs7_fill(1);

    /* "constant time with respect to the padding contents" (security.en.md). */
    ct_warm_up(pkcs7_round);
    AEAD_CHECK_MSG(ct_majority_leak(pkcs7_round, "aead_pkcs7_unpad") == 0,
                   "aead_pkcs7_unpad must not depend on WHERE the pad is wrong");
}

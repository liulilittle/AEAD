/*
 * bench_cxx_overhead.cpp -- proves the C++ facade adds no measurable cost.
 *
 * WHY THE ESTIMATOR IS A PAIRED RATIO
 * -----------------------------------
 * The obvious design -- measure A's minimum, measure B's minimum, divide -- is
 * dominated by machine noise on this host.  AES-GCM currently costs about 319
 * TSC cpb, i.e. roughly 20 million cycles for 64 KiB, and the core clock drifts
 * between ~2.9 and ~4.2 GHz between runs.  Repeated runs of the naive estimator
 * produced deltas from -2.6% to +3.8% for code that compiles to the SAME single
 * call.  That is measurement noise, not overhead.
 *
 * The estimator used here is a PAIRED RATIO:
 *
 *   for each repetition:
 *       t_cpp = time of one facade call
 *       t_c   = time of one direct C call        (immediately after)
 *       t_c2  = time of one direct C call        (immediately after)
 *       t_cpp2= time of one facade call          (immediately after)
 *       ratio = (t_cpp + t_cpp2) / (t_c + t_c2)
 *   report median(ratio) over all repetitions.
 *
 * Because each ratio is formed from four adjacent measurements, any clock or
 * load drift affects numerator and denominator almost equally and cancels in
 * the ratio.  This is the same argument that makes A/B/B/A interleaving valid,
 * applied at the level of the reported statistic rather than only at the level
 * of the raw samples.
 *
 * SETUP IS OUTSIDE THE TIMED REGION on both sides: the key, the facade, the
 * parameter struct and the buffers are all built once.  Inside a timed region
 * only the library work runs.
 *
 * 3 s busy-wait warm-up before the first repetition, so the core is out of its
 * idle clock state.
 *
 * Usage: bench_cxx_overhead [size_bytes] [reps]
 */
#include <aead/aead.hpp>

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>

#if defined(_MSC_VER)
#  include <intrin.h>
static std::uint64_t tsc_now() { return (std::uint64_t)__rdtsc(); }
#elif defined(__x86_64__) || defined(__i386__)
static std::uint64_t tsc_now()
{
    std::uint32_t lo;
    std::uint32_t hi;
    __asm__ __volatile__("lfence\n\trdtsc" : "=a"(lo), "=d"(hi) :: "memory");
    return ((std::uint64_t)hi << 32) | (std::uint64_t)lo;
}
#elif defined(__aarch64__)
/*
 * AArch64 has no TSC.  CNTVCT_EL0 is the virtual counter: a fixed-frequency
 * 64-bit counter that is the closest architectural analogue, and reading it
 * with ISB keeps the measurement from being reordered across the barrier the
 * way `lfence` does on x86.  It is NOT a cycle counter -- the frequency is
 * typically 1 GHz rather than the core clock -- so absolute numbers are not
 * comparable with the x86 build.  This benchmark only reports RATIOS of the
 * same operation measured on the same machine, which the constant frequency
 * preserves.
 */
static std::uint64_t tsc_now()
{
    std::uint64_t v;
    __asm__ __volatile__("isb\n\tmrs %0, cntvct_el0" : "=r"(v) :: "memory");
    return v;
}
#else
/* Portable fallback: a monotonic clock, for any other architecture. */
#  include <chrono>
static std::uint64_t tsc_now()
{
    return (std::uint64_t)std::chrono::steady_clock::now()
        .time_since_epoch().count();
}
#endif

namespace {

void warm_up()
{
    std::uint64_t acc = 1u;
    for (std::uint64_t i = 0; i < 900000000ull; i++) {
        acc = acc * 6364136223846793005ull + 1442695040888963407ull;
    }
    if (acc == 0u) {
        std::fputs("unreachable\n", stderr);
    }
}

int cmp_double(const void *a, const void *b)
{
    double x = *static_cast<const double *>(a);
    double y = *static_cast<const double *>(b);
    return (x < y) ? -1 : (x > y) ? 1 : 0;
}

double median_of(std::vector<double> v)
{
    if (v.empty()) {
        return 0.0;
    }
    std::qsort(&v[0], v.size(), sizeof(double), cmp_double);
    return v[v.size() / 2u];
}

void fill_pattern(std::uint8_t *p, std::size_t n, std::uint8_t seed)
{
    for (std::size_t i = 0; i < n; i++) {
        p[i] = static_cast<std::uint8_t>(seed + i * 7u + (i >> 3));
    }
}

} /* namespace */

int main(int argc, char **argv)
{
    const std::size_t size =
        (argc > 1) ? (std::size_t)std::strtoul(argv[1], nullptr, 10) : 65536u;
    const int reps_i =
        (argc > 2) ? (int)std::strtol(argv[2], nullptr, 10) : 31;
    const int reps = reps_i > 0 ? reps_i : 31;
    const std::size_t reps_n = static_cast<std::size_t>(reps);

    std::printf("C++ facade vs direct C API -- %zu bytes, %d paired ratios\n",
                size, reps);
    std::printf("TSC cpb; setup outside the timed region on both sides\n\n");

    std::vector<std::uint8_t> keybuf(32);
    fill_pattern(keybuf.data(), keybuf.size(), 0x11);

    aead::key k;
    if (aead::key_init(k, AEAD_CIPHER_AES_256, keybuf.data(),
                       keybuf.size()) != AEAD_OK) {
        std::fputs("key_init failed\n", stderr);
        return 1;
    }
    aead::aead_cipher facade = aead::aead_cipher::of(k, AEAD_MODE_GCM, 16);

    std::vector<std::uint8_t> pt(size), ct(size), back(size);
    std::vector<std::uint8_t> nonce(12), aad(32);
    std::vector<std::uint8_t> tag(16);
    fill_pattern(pt.data(), pt.size(), 0x5a);
    fill_pattern(nonce.data(), nonce.size(), 0x33);
    fill_pattern(aad.data(), aad.size(), 0xa5);

    if (facade.seal(nonce.data(), nonce.size(), aad.data(), aad.size(),
                    pt.data(), pt.size(), ct.data(), ct.size(), tag.data(),
                    tag.size()) != AEAD_OK) {
        std::fputs("seal failed\n", stderr);
        return 1;
    }

    aead_buf ad;
    ad.ptr = aad.data();
    ad.len = aad.size();
    aead_aead_params params;
    std::memset(&params, 0, sizeof(params));
    params.mode = AEAD_MODE_GCM;
    params.key = k.get();
    params.nonce = nonce.data();
    params.nonce_len = nonce.size();
    params.ad = &ad;
    params.ad_count = 1u;
    params.tag = tag.data();
    params.tag_len = tag.size();
    params.in = pt.data();
    params.in_len = pt.size();
    params.out = ct.data();
    params.out_cap = ct.size();

    warm_up();

    std::vector<double> seal_ratio(reps_n), open_ratio(reps_n);
    std::vector<double> seal_cpp_cpb(reps_n), seal_c_cpb(reps_n);
    std::vector<double> open_cpp_cpb(reps_n), open_c_cpb(reps_n);

    const double bytes = static_cast<double>(size);

    for (int r = 0; r < reps; r++) {
        const std::size_t ri = static_cast<std::size_t>(r);

        /* ---- seal: cpp, C, C, cpp (A/B/B/A), paired into one ratio ---- */
        {
            std::uint64_t t0 = tsc_now();
            (void)facade.seal(nonce.data(), nonce.size(), aad.data(),
                              aad.size(), pt.data(), pt.size(), ct.data(),
                              ct.size(), tag.data(), tag.size());
            std::uint64_t t1 = tsc_now();
            double a1 = static_cast<double>(t1 - t0);

            t0 = tsc_now();
            (void)aead_seal(&params);
            t1 = tsc_now();
            double b1 = static_cast<double>(t1 - t0);

            t0 = tsc_now();
            (void)aead_seal(&params);
            t1 = tsc_now();
            double b2 = static_cast<double>(t1 - t0);

            t0 = tsc_now();
            (void)facade.seal(nonce.data(), nonce.size(), aad.data(),
                              aad.size(), pt.data(), pt.size(), ct.data(),
                              ct.size(), tag.data(), tag.size());
            t1 = tsc_now();
            double a2 = static_cast<double>(t1 - t0);

            seal_ratio[ri] = (a1 + a2) / (b1 + b2);
            seal_cpp_cpb[ri] = (a1 + a2) * 0.5 / bytes;
            seal_c_cpb[ri] = (b1 + b2) * 0.5 / bytes;
        }

        /* ---- open ---- */
        {
            params.in = ct.data();
            params.in_len = ct.size();
            params.out = back.data();
            params.out_cap = back.size();

            std::uint64_t t0 = tsc_now();
            (void)facade.open(nonce.data(), nonce.size(), aad.data(),
                              aad.size(), ct.data(), ct.size(), back.data(),
                              back.size(), tag.data(), tag.size());
            std::uint64_t t1 = tsc_now();
            double a1 = static_cast<double>(t1 - t0);

            t0 = tsc_now();
            (void)aead_open(&params);
            t1 = tsc_now();
            double b1 = static_cast<double>(t1 - t0);

            t0 = tsc_now();
            (void)aead_open(&params);
            t1 = tsc_now();
            double b2 = static_cast<double>(t1 - t0);

            t0 = tsc_now();
            (void)facade.open(nonce.data(), nonce.size(), aad.data(),
                              aad.size(), ct.data(), ct.size(), back.data(),
                              back.size(), tag.data(), tag.size());
            t1 = tsc_now();
            double a2 = static_cast<double>(t1 - t0);

            open_ratio[ri] = (a1 + a2) / (b1 + b2);
            open_cpp_cpb[ri] = (a1 + a2) * 0.5 / bytes;
            open_c_cpb[ri] = (b1 + b2) * 0.5 / bytes;
        }
    }

    const double seal_r = median_of(seal_ratio);
    const double open_r = median_of(open_ratio);

    std::printf("%-10s %14s %14s %12s\n", "operation", "cpp cpb (med)",
                "C cpb (med)", "paired ratio");
    std::printf("%-10s %14.4f %14.4f %11.4fx\n", "seal",
                median_of(seal_cpp_cpb), median_of(seal_c_cpb), seal_r);
    std::printf("%-10s %14.4f %14.4f %11.4fx\n", "open",
                median_of(open_cpp_cpb), median_of(open_c_cpb), open_r);

    const double seal_delta = (seal_r - 1.0) * 100.0;
    const double open_delta = (open_r - 1.0) * 100.0;
    const double worst = seal_delta > open_delta ? seal_delta : open_delta;

    std::printf("\nseal delta %+.3f%%, open delta %+.3f%% (threshold +2.000%%)\n",
                seal_delta, open_delta);
    if (worst > 2.0) {
        std::printf("RESULT: FAIL -- wrapper overhead above 2%%\n");
        return 1;
    }
    std::printf("RESULT: PASS -- wrapper overhead within 2%%\n");
    return 0;
}

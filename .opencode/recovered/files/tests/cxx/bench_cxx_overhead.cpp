


































































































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


























    }
    if (argc > 3) {
        std::fprintf(stderr,
                     "error: usage: %s [size] [reps]\n", argv[0]);
        return 2;
    }
    const std::size_t reps_n = static_cast<std::size_t>(reps);

    std::printf("C++ facade vs direct C API -- %zu bytes, %d paired ratios\n",
                size, reps);
    std::printf("TSC cpb; setup outside the timed region on both sides\n\n");

    std::vector<std::uint8_t> keybuf(32);
    fill_pattern(keybuf.data(), keybuf.size(), 0x11);












































    std::vector<double> seal_cpp_cpb(reps_n), seal_c_cpb(reps_n);
    std::vector<double> open_cpp_cpb(reps_n), open_c_cpb(reps_n);

    const double bytes = static_cast<double>(size);

    for (int r = 0; r < reps; r++) {
        const std::size_t ri = static_cast<std::size_t>(r);

        /* ---- seal: cpp, C, C, cpp (A/B/B/A), paired into one ratio ---- */
        {

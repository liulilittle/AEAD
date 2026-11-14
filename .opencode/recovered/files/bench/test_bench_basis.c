





















































































































































































































                CHECK_MSG(verified == 1,
                          "AES-128-GCM row is not verified: our output and the "
                          "reference disagreed (a whole-call variant that "
                          "writes the wrong bytes or skips the tag lands here)");
                if (verified == 1) {
                    CHECK_MSG(split_v > 0.0, "verified row has ossl_min <= 0");
                    CHECK_MSG(whole_v > 0.0,
                              "verified row has ossl_whole_min <= 0: the "
                              "whole-call variant produced nothing");
                    CHECK_MSG(whole_v > split_v,
                              "whole-call OpenSSL time is not larger than the "
                              "split-basis time: the variant stopped doing "
                              "init/final inside the timer");
                    CHECK_MSG(ratio > 0.0, "ratio_ossl_whole not computed");
                    CHECK_MSG(ratio < 1.0,
                              "short-message whole-call ratio >= 1.0: our "
                              "atomic seal is expected to beat OpenSSL's full "
                              "message setup by a wide margin here");
                }
            }
        }
    }

    CHECK_MSG(have_header, "bench produced no TSV header");
    CHECK_MSG(have_openssl,
              "no row carried OpenSSL numbers: this test is meaningless and "
              "must not pass silently (it is built into a tree that links "
              "libcrypto)");
    CHECK_MSG(have_row, "bench produced no AES-128-GCM row");

    printf("test_bench_basis: %d checks, %d failures\n", g_checks, g_fail);
    return g_fail == 0 ? 0 : 1;
}

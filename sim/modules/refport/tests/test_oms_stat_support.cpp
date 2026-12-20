// Exercises the reference's own oms_stat_support.ex.c, compiled into this product as C.
//
// PROVENANCE: ours. The expected values are computed here from the formulas the reference file
// implements, not copied from it; where a case pins a behaviour that is a choice rather than
// arithmetic (population variance, the -1e-12 clamp, OPC_DBL_INVALID on an empty sample set) the
// comment says so, because those are what a reimplementation would get wrong.
//
// What this test is for: it is the evidence that reference C runs against this product's kernel.
// oms_stat_support calls one kernel procedure, op_prg_mem_alloc, and that call goes through
// opnet.h into netlab::process::kp::op_prg_mem_alloc.

#include <atomic>
#include <cstring>
#include <thread>
#include <vector>

#include <catch2/catch_test_macros.hpp>

extern "C" {
#include <oms_stat_support.h>
}

namespace {

// Bit-level equality: determinism in this project is bit-identical, not approximate.
bool same_bits(double a, double b) { return std::memcmp(&a, &b, sizeof a) == 0; }

const double kSamples[] = {1.5, 2.25, 0.75, 4.0, 3.125};

}  // namespace

TEST_CASE("oms_stat_info_create allocates through the kernel and starts empty", "[refport]") {
    OmsT_Stat_Data* d = oms_stat_info_create();
    REQUIRE(d != nullptr);
    // op_prg_mem_alloc is specified to zero the block; oms_stat_data_init then writes the same
    // zeroes. Both paths are exercised: the struct must be all zeroes either way.
    CHECK(same_bits(d->sample_sum, 0.0));
    CHECK(same_bits(d->sample_sq_sum, 0.0));
    CHECK(same_bits(d->sample_count, 0.0));
    CHECK(same_bits(d->total_weight, 0.0));

    // An empty set has no average and no variance, and the reference says so with its double
    // sentinel rather than with a status code.
    CHECK(same_bits(oms_stat_average_obtain(d), OPC_DBL_INVALID));
    CHECK(same_bits(oms_stat_variance_obtain(d), OPC_DBL_INVALID));
    CHECK(same_bits(oms_stat_weighted_average_obtain(d), OPC_DBL_INVALID));
    CHECK(same_bits(oms_stat_weighted_variance_obtain(d), OPC_DBL_INVALID));
    CHECK(same_bits(oms_stat_point_deviance_obtain(d, 1.0), OPC_DBL_INVALID));

    op_prg_mem_free(d);
}

TEST_CASE("unweighted average and variance", "[refport]") {
    OmsT_Stat_Data d;
    oms_stat_data_init(&d);
    double sum = 0.0, sq = 0.0, n = 0.0;
    for (double x : kSamples) {
        oms_stat_sample_add(&d, x);
        sum += x;
        sq += x * x;
        n += 1.0;
    }
    // Accumulators, bit for bit, in the same order the reference accumulates them.
    CHECK(same_bits(d.sample_sum, sum));
    CHECK(same_bits(d.sample_sq_sum, sq));
    CHECK(same_bits(d.sample_count, n));

    const double avg = sum / n;
    CHECK(same_bits(oms_stat_average_obtain(&d), avg));

    // POPULATION variance (divide by n), computed as E[x^2] - E[x]^2. Not the unbiased
    // n-1 estimator, and not a two-pass sum of squared deviations: the one-pass form is what
    // the reference uses, and the three disagree in the last bits.
    const double var = (sq / n) - (avg * avg);
    CHECK(same_bits(oms_stat_variance_obtain(&d), var));
    CHECK(same_bits(oms_stat_normalized_variance_obtain(&d), var / n));

    // Point deviance is sqrt((x - mean)^2), i.e. the absolute deviation of one sample.
    const double x = 4.0;
    CHECK(same_bits(oms_stat_point_deviance_obtain(&d, x), (x > avg ? x - avg : avg - x)));
}

TEST_CASE("the variance clamp turns round-off noise into exactly zero", "[refport]") {
    // Identical samples have zero variance mathematically; in one-pass double arithmetic
    // E[x^2] - E[x]^2 can land just below zero. The reference clamps a result in
    // (-1e-12, 0) to exactly 0.0 and leaves anything more negative alone. Whatever this
    // machine's rounding does, the result must never be negative.
    OmsT_Stat_Data d;
    oms_stat_data_init(&d);
    for (int i = 0; i < 7; ++i) oms_stat_sample_add(&d, 0.1);

    const double raw = (d.sample_sq_sum / d.sample_count) -
                       ((d.sample_sum / d.sample_count) * (d.sample_sum / d.sample_count));
    const double got = oms_stat_variance_obtain(&d);
    if (raw < 0.0 && raw > -1e-12) {
        CHECK(same_bits(got, 0.0));
    } else {
        CHECK(same_bits(got, raw));
    }
    CHECK(got >= 0.0);
}

TEST_CASE("weighted average and variance divide by total weight, not by count", "[refport]") {
    OmsT_Stat_Data d;
    oms_stat_data_init(&d);
    const double w[] = {0.5, 2.0, 1.25, 4.0, 0.25};
    double sum = 0.0, sq = 0.0, tw = 0.0, n = 0.0;
    for (int i = 0; i < 5; ++i) {
        oms_stat_weighted_sample_add(&d, kSamples[i], w[i]);
        sum += kSamples[i] * w[i];
        sq += (kSamples[i] * kSamples[i]) * w[i];
        tw += w[i];
        n += 1.0;
    }
    CHECK(same_bits(d.total_weight, tw));
    CHECK(same_bits(d.sample_count, n));

    // The weighted average divides the weighted sum by the TOTAL WEIGHT; the unweighted average
    // on the same accumulators divides by the COUNT. Both are offered and they differ.
    const double wavg = sum / tw;
    CHECK(same_bits(oms_stat_weighted_average_obtain(&d), wavg));
    CHECK(same_bits(oms_stat_average_obtain(&d), sum / n));
    CHECK(same_bits(oms_stat_weighted_variance_obtain(&d), (sq / tw) - (wavg * wavg)));
}

TEST_CASE("weighted delete is the exact inverse of weighted add", "[refport]") {
    OmsT_Stat_Data d;
    oms_stat_data_init(&d);
    oms_stat_weighted_sample_add(&d, 3.0, 2.0);
    oms_stat_weighted_sample_add(&d, 5.0, 4.0);
    const double avg_before = oms_stat_weighted_average_obtain(&d);

    oms_stat_weighted_sample_add(&d, 11.0, 0.5);
    oms_stat_weighted_sample_delete(&d, 11.0, 0.5);

    // Exact because 11.0, 0.5 and the running sums are all representable; the reference's
    // subtract-to-remove is only safe for that reason, which is worth pinning.
    CHECK(same_bits(oms_stat_weighted_average_obtain(&d), avg_before));
    CHECK(same_bits(d.sample_count, 2.0));
    CHECK(same_bits(d.total_weight, 6.0));
}

TEST_CASE("reference arithmetic is bit-identical across threads", "[refport][determinism]") {
    // Determinism is a contract and ported code is held to it. This file has no rng draw and no
    // container, so the only way it could vary is the floating-point accumulation itself; the
    // check is that the same sample sequence gives the same bits whatever thread runs it, and
    // that running several at once changes nothing.
    auto run = [] {
        OmsT_Stat_Data* d = oms_stat_info_create();
        for (int rep = 0; rep < 64; ++rep)
            for (double x : kSamples) oms_stat_sample_add(d, x * (rep + 1));
        const double v = oms_stat_variance_obtain(d);
        const double a = oms_stat_average_obtain(d);
        op_prg_mem_free(d);
        return std::pair<double, double>{a, v};
    };

    const auto expected = run();
    for (unsigned threads : {1u, 2u, 4u, 8u}) {
        std::vector<std::pair<double, double>> results(threads);
        std::vector<std::thread> pool;
        pool.reserve(threads);
        for (unsigned i = 0; i < threads; ++i) pool.emplace_back([&, i] { results[i] = run(); });
        for (auto& t : pool) t.join();
        for (const auto& r : results) {
            CHECK(same_bits(r.first, expected.first));
            CHECK(same_bits(r.second, expected.second));
        }
    }
}

// netlab::rng::Mrg32k3a. That it is bit-identical to ns-3.46's RngStream is shown against the
// vendored ns-3 itself (sim/modules/ns3host/tests/test_rng.cpp); these are its own properties.
#include <catch2/catch_test_macros.hpp>

#include <cstdint>

#include "netlab/rng/mrg32k3a.hpp"

using netlab::rng::Mrg32k3a;

TEST_CASE("Mrg32k3a: stream 0, substream 0 runs the two recurrences from the seed", "[rng][mrg32k3a]") {
    // The recurrences of L'Ecuyer 1999, written out independently of the implementation.
    const std::uint64_t m1 = 4294967087ull, m2 = 4294944443ull;
    std::int64_t x1[3] = {7, 7, 7}, x2[3] = {7, 7, 7};
    Mrg32k3a g(7, 0, 0);
    for (int i = 0; i < 1000; ++i) {
        std::int64_t p1 = (1403580 * x1[1] - 810728 * x1[0]) % static_cast<std::int64_t>(m1);
        if (p1 < 0) p1 += static_cast<std::int64_t>(m1);
        std::int64_t p2 = (527612 * x2[2] - 1370589 * x2[0]) % static_cast<std::int64_t>(m2);
        if (p2 < 0) p2 += static_cast<std::int64_t>(m2);
        x1[0] = x1[1]; x1[1] = x1[2]; x1[2] = p1;
        x2[0] = x2[1]; x2[1] = x2[2]; x2[2] = p2;
        const std::int64_t d = p1 > p2 ? p1 - p2 : p1 - p2 + static_cast<std::int64_t>(m1);
        const double u = static_cast<double>(d) * (1.0 / (4294967087.0 + 1.0));
        REQUIRE(g.uniform() == u);
    }
}

TEST_CASE("Mrg32k3a: one stream is 2^51 substreams", "[rng][mrg32k3a]") {
    // A stream is 2^127 steps and a substream 2^76, so stream k starts where substream k * 2^51
    // of stream 0 does: the two advances, through different matrix powers, must agree.
    for (std::uint64_t k : {1ull, 2ull, 3ull, 1000ull}) {
        Mrg32k3a a(12345, k, 0);
        Mrg32k3a b(12345, 0, k << 51);
        REQUIRE(a.state() == b.state());
        for (int i = 0; i < 16; ++i) REQUIRE(a.uniform() == b.uniform());
    }
}

TEST_CASE("Mrg32k3a: outputs lie in (0,1) and streams differ", "[rng][mrg32k3a]") {
    Mrg32k3a a(1, 0, 1), b(1, 1, 1), c(1, 0, 2);
    bool differ_b = false, differ_c = false;
    for (int i = 0; i < 10000; ++i) {
        const double u = a.uniform();
        REQUIRE(u > 0.0);
        REQUIRE(u < 1.0);
        const double v = b.uniform(), w = c.uniform();
        differ_b = differ_b || v != u;
        differ_c = differ_c || w != u;
    }
    REQUIRE(differ_b);
    REQUIRE(differ_c);
}

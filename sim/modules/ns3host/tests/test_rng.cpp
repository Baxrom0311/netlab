// Random numbers in a hosted world (sim/docs/ns3host.md, "Random numbers").
#include <catch2/catch_test_macros.hpp>

#include <cstdint>

#include "ns3/rng-stream.h"
#include "netlab/rng/mrg32k3a.hpp"

TEST_CASE("ns3host: netlab's MRG32k3a draws what ns-3.46's RngStream draws", "[ns3host][rng]") {
    // No world is selected on this thread, so RngStream runs upstream's own code.
    struct Case {
        std::uint32_t seed;
        std::uint64_t stream, substream;
    };
    const Case cases[] = {{1, 0, 1},          {1, 1, 1},          {1, 2, 1},       {3, 7, 7},
                          {12345, 1000, 3},   {1, (1ull << 63) + 5, 1}, {4294944442u, 9, 1ull << 40},
                          {42, 123456789, 0}, {1, 0, 0}};
    for (const Case& c : cases) {
        ns3::RngStream theirs(c.seed, c.stream, c.substream);
        netlab::rng::Mrg32k3a ours(c.seed, c.stream, c.substream);
        for (int i = 0; i < 20000; ++i) {
            const double a = theirs.RandU01(), b = ours.uniform();
            if (a != b) {
                INFO("seed " << c.seed << " stream " << c.stream << " substream " << c.substream << " draw " << i);
                REQUIRE(a == b);
            }
        }
    }
}

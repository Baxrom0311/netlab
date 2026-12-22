// The default configuration's fingerprints, written to a file so that the tree before the
// propagation change and the tree after it can be compared byte for byte. Uses nothing the change
// added. sim/docs/wireless.md section 12.7.
#include <cstdint>
#include <fstream>
#include <string>
#include <vector>

#include <catch2/catch_test_macros.hpp>

#include "propagation_scenarios.hpp"

using namespace netlab;
using namespace netlab::wireless;
using namespace netlab::wireless::test;
using namespace netlab::wireless::test::prop_scenarios;

TEST_CASE("[.][measure][defaults] write the default-configuration fingerprints of existing scenarios",
          "[.][measure][defaults]") {
    // For the byte-identity check of sim/docs/wireless.md section 12.7: this case uses no API the
    // propagation change added, so the same source builds against the tree before the change and
    // after it, and the two files it writes are compared with cmp. Run:
    //   netlab_wireless_tests "[measure][defaults]"  (writes default-fingerprints.txt in the cwd)
    std::ofstream out("default-fingerprints.txt");
    for (const std::uint64_t seed : {1u, 7u}) {
        Scenario s(seed, 2, 2);
        add_cross_partition_load(s, 2);
        const std::vector<StationNode> nodes = build(s, true);
        REQUIRE(s.n().run_until(SimTime::from_seconds(0.6)).has_value());
        out << "scenario moving-6 seed " << seed << '\n' << fingerprint(s, nodes);
    }
    {
        Scenario s(5, 1, 1);
        std::vector<StationNode> nodes;
        StationOptions ap;
        ap.address = 100;
        ap.bss_id = 7;
        ap.access_point = true;
        ap.data_rate_bps = 11'000'000.0;
        ap.beacon_interval = SimTime::from_seconds(0.05);
        ap.start_time = -1.0;
        nodes.push_back(s.b().add_station("ap", ap));
        for (int i = 0; i < 4; ++i) {
            StationOptions o;
            o.address = i + 1;
            o.bss_id = 7;
            o.position = Position{60.0 * i - 90.0, 20.0, 0};
            o.data_rate_bps = 11'000'000.0;
            o.traffic_destination = (i + 1) % 4 + 1;
            o.packet_size = "exponential (6000.0)";
            o.interarrival = "exponential (0.002)";
            o.start_time = 0.1;
            o.rts_threshold_octets = 256;
            o.frag_threshold_octets = 512;
            nodes.push_back(s.b().add_station("st" + std::to_string(i), o));
        }
        REQUIRE(s.n().run_until(SimTime::from_seconds(1.0)).has_value());
        out << "scenario bss-rts-frag seed 5\n" << fingerprint(s, nodes);
    }
    {
        Scenario s(9, 1, 1);
        std::vector<StationNode> nodes;
        for (const double x : {0.0, 900.0, -880.0}) {
            StationOptions o;
            o.address = static_cast<std::int64_t>(nodes.size()) + 1;
            o.position = Position{x, 0, 0};
            o.data_rate_bps = 11'000'000.0;
            o.traffic_destination = nodes.empty() ? kBroadcastAddr : 1;
            o.packet_size = "constant (1500)";
            o.interarrival = "exponential (0.003)";
            o.start_time = 0.1;
            nodes.push_back(s.b().add_station("e" + std::to_string(nodes.size()), o));
        }
        REQUIRE(s.n().run_until(SimTime::from_seconds(1.0)).has_value());
        out << "scenario edge-of-range seed 9\n" << fingerprint(s, nodes);
    }
    out.close();
    std::ifstream back("default-fingerprints.txt", std::ios::binary | std::ios::ate);
    WARN("default-fingerprints.txt: " << static_cast<long long>(back.tellg()) << " bytes");
}

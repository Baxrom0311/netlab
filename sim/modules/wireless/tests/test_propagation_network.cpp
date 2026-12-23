// The propagation models in whole runs: bit-identical over partitions and threads with shadowing
// and fading on, per-link isolation of the draws, the default unchanged, and one result that
// fading moves in the direction the physics says it must. sim/docs/wireless.md section 12.
#include <cmath>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

#include <catch2/catch_test_macros.hpp>

#include "propagation_scenarios.hpp"

using namespace netlab;
using namespace netlab::wireless;
using namespace netlab::wireless::test;
using namespace netlab::wireless::test::prop_scenarios;
namespace prop = netlab::wireless::propagation;

namespace {

// 3GPP UMi street canyon with LOS/NLOS conditions updated every 50 ms and shadowing re-correlated
// every 20 ms, plus Nakagami fading per transmission: every keyed draw of propagation.hpp in use.
prop::Config fading_config() {
    prop::Config c;
    prop::ThreeGpp t;
    t.scenario = prop::ThreeGppScenario::UMiStreetCanyon;
    t.condition_update_period = SimTime::from_ms(50);
    t.shadowing_update_period = SimTime::from_ms(20);
    c.loss = t;
    c.fading = prop::Fading{};
    return c;
}

std::string run_once(std::uint32_t partitions, std::uint32_t threads, bool extra = false,
                     std::uint64_t seed = 1, bool fading = true, bool with_medium = true) {
    Scenario s(seed, partitions, threads);
    add_cross_partition_load(s, partitions);
    if (fading) {
        PipelineDefaults d;
        d.propagation = fading_config();
        REQUIRE(s.s().install_standard_pipeline(d).has_value());
    }
    const std::vector<StationNode> nodes = build(s, extra);
    if (partitions > 1) REQUIRE(s.n().sim().min_cross_lookahead() == kFillerDelay);
    REQUIRE(s.n().run_until(SimTime::from_seconds(0.6)).has_value());
    CHECK(s.n().errors().empty());
    if (partitions > 1) CHECK(s.n().sim().windows_executed() > 1);
    CHECK(s.n().late_cancels() == 0);
    return fingerprint(s, nodes, with_medium);
}

// A run under any propagation config (the catalogue's partition test below).
std::string run_config(const prop::Config& c, std::uint32_t partitions, std::uint32_t threads, std::uint64_t seed = 1) {
    Scenario s(seed, partitions, threads);
    add_cross_partition_load(s, partitions);
    PipelineDefaults d;
    d.propagation = c;
    REQUIRE(s.s().install_standard_pipeline(d).has_value());
    const std::vector<StationNode> nodes = build(s, false);
    REQUIRE(s.n().run_until(SimTime::from_seconds(0.6)).has_value());
    CHECK(s.n().errors().empty());
    if (partitions > 1) CHECK(s.n().sim().windows_executed() > 1);
    CHECK(s.n().late_cancels() == 0);
    return fingerprint(s, nodes, true);
}

void report_divergence(const std::string& reference, const std::string& got, const std::string& what) {
    std::size_t i = 0;
    while (i < got.size() && i < reference.size() && got[i] == reference[i]) ++i;
    const std::size_t from = i > 200 ? i - 200 : 0;
    FAIL(what << " diverged at byte " << i << " of " << reference.size() << "\n  reference: ..."
              << reference.substr(from, 400) << "\n  got:       ..." << got.substr(from, 400));
}

}  // namespace

TEST_CASE("with 3GPP shadowing and Nakagami fading on, a run is bit-identical over 1/2/4 partitions "
          "and 1/2/4/8 threads",
          "[wireless][propagation][determinism]") {
    const std::string reference = run_once(1, 1);
    REQUIRE(reference.size() > 10'000);
    WARN("fingerprint of the reference configuration: " << reference.size() << " bytes");  // section 12.5
    // The fading is really there: a different seed gives a different run.
    REQUIRE(run_once(1, 1, false, 2) != reference);
    for (const std::uint32_t p : {1u, 2u, 4u})
        for (const std::uint32_t t : {1u, 2u, 4u, 8u}) {
            const std::string got = run_once(p, t);
            if (got != reference)
                report_divergence(reference, got, "partitions=" + std::to_string(p) + " threads=" + std::to_string(t));
            CHECK(got == reference);
        }
}

TEST_CASE("a listener added behind the stations does not move any of their propagation draws",
          "[wireless][propagation][determinism]") {
    // Every draw is keyed by its own link and epoch, so a seventh receiver -- which joins every
    // receiver group and so adds a power-stage evaluation, a fading draw and a shadowing link to
    // every frame -- changes nothing the six stations see. A generator drawn in call order fails
    // this: the listener's draws are interleaved with theirs and shift every one after the first.
    // The medium's network-wide counters are left out: they count the listener's receptions too.
    const std::string without = run_once(1, 1, false, 1, true, false);
    const std::string with = run_once(1, 1, true, 1, true, false);
    REQUIRE(without.size() > 10'000);
    if (with != without) report_divergence(without, with, "with the listener");
    CHECK(with == without);
}

TEST_CASE("installing the default propagation config explicitly changes nothing",
          "[wireless][propagation][defaults]") {
    auto run = [](bool explicit_default) {
        Scenario s(3, 1, 1);
        if (explicit_default) {
            PipelineDefaults d;
            d.propagation = prop::Config{};
            REQUIRE(s.s().install_standard_pipeline(d).has_value());
        }
        const std::vector<StationNode> nodes = build(s, false);
        REQUIRE(s.n().run_until(SimTime::from_seconds(0.6)).has_value());
        return fingerprint(s, nodes);
    };
    const std::string a = run(false);
    REQUIRE(a.size() > 10'000);
    CHECK(run(true) == a);
}

TEST_CASE("Rayleigh fading on a comfortable link costs retransmissions that free space never does",
          "[wireless][propagation][nakagami]") {
    // Two stations 30 m apart under log-distance (exponent 3, 46.6777 dB at 1 m): 5 mW arrives at
    // 6.99 - 46.68 - 44.31 = -84.0 dBm, 11 dB above the -95 dBm reception threshold. Without
    // fading nothing is ever lost. With Nakagami m = 1 (Rayleigh) the power falls below the
    // threshold with probability 1 - exp(-10^(-1.1)) = 7.6 % per frame, and a deep fade above it
    // can still corrupt bits, so data frames and ACKs are lost and retried. With the mean above
    // the cliff, fading can only cost: more retries and rejections, and no more delivered.
    struct Out {
        std::uint64_t retries, delivered, rejected;
    };
    auto run = [](bool fading) {
        Scenario s(11, 1, 1);
        PipelineDefaults d;
        d.propagation.loss = prop::LogDistance{};
        if (fading) {
            prop::Fading f;
            f.nakagami.m0 = f.nakagami.m1 = f.nakagami.m2 = 1.0;
            d.propagation.fading = f;
        }
        REQUIRE(s.s().install_standard_pipeline(d).has_value());
        StationOptions a;
        a.address = 1;
        a.position = Position{0, 0, 0};
        a.traffic_destination = 2;
        a.packet_size = "constant (2000)";
        a.interarrival = "constant (0.01)";
        a.start_time = 0.05;
        const StationNode sa = s.b().add_station("a", a);
        StationOptions b = a;
        b.address = 2;
        b.position = Position{30, 0, 0};
        b.with_traffic_stack = false;
        const StationNode sb = s.b().add_station("b", b);
        REQUIRE(s.n().run_until(SimTime::from_seconds(4.0)).has_value());
        CHECK(s.n().errors().empty());
        const WlanMac* ma = s.mac_of(sa);
        const WlanMac* mb = s.mac_of(sb);
        REQUIRE(ma != nullptr);
        REQUIRE(mb != nullptr);
        return Out{ma->retries(), mb->msdus_delivered(), s.rx_of(sb)->rejected() + s.rx_of(sa)->rejected()};
    };
    const Out plain = run(false);
    const Out faded = run(true);
    // Printed for sim/docs/wireless.md section 12.8.
    WARN("Rayleigh scenario, 4 s: without fading " << plain.retries << " retries, " << plain.delivered
                                                   << " delivered, " << plain.rejected << " rejected; with: "
                                                   << faded.retries << ", " << faded.delivered << ", " << faded.rejected);
    INFO("without fading: " << plain.retries << " retries, " << plain.delivered << " delivered, " << plain.rejected
                            << " rejected; with: " << faded.retries << ", " << faded.delivered << ", " << faded.rejected);
    REQUIRE(plain.delivered > 300);
    CHECK(plain.retries == 0);
    CHECK(plain.rejected == 0);
    CHECK(faded.retries > 10);
    CHECK(faded.rejected > 10);
    CHECK(faded.delivered <= plain.delivered);
}

TEST_CASE("the ns-3 catalogue's keyed draws: V2V NLOSv blockage and RandomPropagationLossModel runs are "
          "bit-identical over 1/2/4 partitions and 1/4/8 threads",
          "[wireless][propagation][determinism][v2v]") {
    // V2V urban with the probabilistic LOS/NLOS/NLOSv condition at medium density, 20 % trucks and
    // shadowing: the condition, the blockage (Salt::V2vBlockage) and the shadowing draws. And a
    // RandomPropagationLossModel with a uniform 60..95 dB loss (Salt::RandomLoss), a draw for every
    // transmission and receiver.
    prop::Config v2v;
    prop::ThreeGpp t;
    t.scenario = prop::ThreeGppScenario::V2vUrban;
    t.vehicle_density = ns3::VehicleDensity::Medium;
    t.perc_type3_vehicles = 20;
    t.condition_update_period = SimTime::from_ms(50);
    t.shadowing_update_period = SimTime::from_ms(20);
    v2v.loss = t;
    prop::Config random;
    random.loss = prop::RandomLoss{prop::RandomLoss::Kind::Uniform, 60.0, 95.0};
    for (const auto& [name, c] : {std::pair{"v2v", v2v}, std::pair{"random", random}}) {
        INFO(name);
        const std::string reference = run_config(c, 1, 1);
        REQUIRE(reference.size() > 10'000);
        REQUIRE(run_config(c, 1, 1, 2) != reference);  // the draws are really there
        for (const std::uint32_t p : {1u, 2u, 4u})
            for (const std::uint32_t th : {1u, 4u, 8u}) {
                const std::string got = run_config(c, p, th);
                if (got != reference)
                    report_divergence(reference, got,
                                      std::string(name) + " partitions=" + std::to_string(p) + " threads=" + std::to_string(th));
                CHECK(got == reference);
            }
    }
}

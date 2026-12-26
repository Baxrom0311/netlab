// The wireless module's MAC beside the reference's own, scenario by scenario.
//
// `wlan-dcf-two-station` compares our MAC with twenty runs of the reference simulator, but in one
// scenario: one sender, nothing contending. `wlan-dcf-two-station-refmac` showed that the
// reference's own `wlan_mac`, run in this kernel over this medium, reproduces that capture line for
// line. So the reference's MAC here is an oracle that needs no capture, and this grid runs it and
// ours side by side, on the same seeds, in the scenarios the capture never reaches: saturation,
// traffic in both directions, several senders. Finding W32 was found this way (the 800 us row).
//
// Each row is run on five seeds by both MACs. For every figure the table prints both twenty-run
// style means, and the test requires them to agree within four standard errors of the difference
// (each side's per-run standard deviation over sqrt(5), in quadrature) or a stated floor, whichever
// is larger: the band rule of sim/validation/cases/mm1-queue.md applied to a smaller sample. The
// two MACs draw from the same streams wherever they make the same calls, so most rows agree far
// inside that.
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include "case_wlan_dcf.hpp"
#include "netlab/process/module.hpp"
#include "netlab/wireless/constants.hpp"
#include "netlab/wireless/medium.hpp"

// The reference's WLAN MAC allocates its flags, receiver-channel state, queues, peer table and
// ICIs once for the run and frees none of them (both termination blocks are empty,
// refport/ref/src/wlan_mac.pr.c:9159-9166, as is the interface's): the same names
// src/main.cpp suppresses for wlan-dcf-two-station-refmac, and nothing of ours.
extern "C" const char* __lsan_default_suppressions();
extern "C" const char* __lsan_default_suppressions() {
    return "leak:wlan_mac_sv_init\n"
           "leak:wlan_mac_higher_layer_intf_sv_init\n"
           "leak:ref/src/wlan_mac.pr.c\n";
}

using namespace netlab;
using netlab::validate::WlanGridScenario;
using netlab::validate::WlanGridStation;

namespace {

constexpr double kWarmup = 1.0;
constexpr double kEnd = 11.0;
const std::vector<std::uint64_t> kSeeds = {1415, 9265, 3589, 7932, 3846};

// What one run produced, per station, over [kWarmup, kEnd).
struct StationFigures {
    double sent = 0, received = 0, mad_count = 0, mad_mean = 0, delay_mean = 0, retx = 0, backoffs = 0,
           backoff_mean = 0, retry_drops = 0, overflow_drops = 0;
};

struct Window {
    double n = 0, sum = 0;
    void add(double v) { n += 1; sum += v; }
    double mean() const { return n > 0 ? sum / n : 0.0; }
};

Window window(const process::Network& net, process::ObjId m, std::string_view name, bool nonzero_only) {
    Window w;
    if (const auto* s = net.local_stat(m, name))
        for (const auto& sm : *s) {
            const double t = sm.time.seconds();
            if (t < kWarmup || t >= kEnd || std::isnan(sm.value)) continue;
            if (nonzero_only && sm.value == 0.0) continue;
            w.add(sm.value);
        }
    return w;
}

std::vector<StationFigures> run_one(const WlanGridScenario& sc, std::uint64_t seed, bool refmac) {
    auto shared = std::make_unique<wireless::WirelessShared>();
    process::Network net({.seed = seed, .partitions = 1, .threads = 1});
    auto built = refmac ? validate::build_wlan_grid_refmac(net, *shared, sc)
                        : validate::build_wlan_grid_native(net, *shared, sc);
    REQUIRE(built.has_value());
    REQUIRE(net.run_until(SimTime::from_seconds(kEnd)).has_value());
    for (const auto& e : net.errors()) UNSCOPED_INFO("error: " << e.message);
    REQUIRE(net.errors().empty());
    REQUIRE_FALSE(net.sim_ended());
    std::vector<StationFigures> out;
    for (const auto& st : *built) {
        StationFigures f;
        f.sent = window(net, st.source, "Traffic Source.Traffic Sent (packets)", true).n;
        f.received = window(net, st.sink, "Traffic Sink.Traffic Received (packets)", true).n;
        const auto mad = window(net, st.mac, wireless::stat::kMediaAccessDelay, false);
        f.mad_count = mad.n;
        f.mad_mean = mad.mean();
        f.delay_mean = window(net, st.mac, wireless::stat::kDelay, false).mean();
        f.retx = window(net, st.mac, wireless::stat::kRetransmissionAttempts, false).sum;
        const auto bo = window(net, st.mac, wireless::stat::kBackoffSlots, false);
        f.backoffs = bo.n;
        f.backoff_mean = bo.mean();
        f.retry_drops = window(net, st.mac, wireless::stat::kDroppedRetryPackets, true).n;
        f.overflow_drops = window(net, st.mac, wireless::stat::kDroppedOverflowPackets, true).n;
        out.push_back(f);
    }
    return out;
}

struct Spread {
    double mean = 0, sd = 0;
};
Spread spread(const std::vector<double>& v) {
    Spread s;
    for (double x : v) s.mean += x;
    s.mean /= static_cast<double>(v.size());
    double ss = 0;
    for (double x : v) ss += (x - s.mean) * (x - s.mean);
    s.sd = v.size() > 1 ? std::sqrt(ss / static_cast<double>(v.size() - 1)) : 0.0;
    return s;
}

// One figure of one station: our mean, the reference MAC's, and whether they agree.
struct Figure {
    const char* name;
    double StationFigures::*field;
    double rel_floor;  // the smallest band, relative to the reference MAC's mean
    double abs_floor;  // and absolute
};
const Figure kFigures[] = {
    {"sent", &StationFigures::sent, 0.0, 0.5},
    {"received", &StationFigures::received, 0.01, 0.5},
    {"media access delays", &StationFigures::mad_count, 0.01, 0.5},
    {"media access delay mean (s)", &StationFigures::mad_mean, 0.05, 1e-6},
    {"delay mean (s)", &StationFigures::delay_mean, 0.05, 1e-6},
    {"retransmissions", &StationFigures::retx, 0.10, 2.0},
    {"backoffs", &StationFigures::backoffs, 0.01, 0.5},
    {"backoff slots mean", &StationFigures::backoff_mean, 0.05, 0.05},
    {"retry drops", &StationFigures::retry_drops, 0.10, 2.0},
    {"overflow drops", &StationFigures::overflow_drops, 0.05, 2.0},
};

void compare(const char* row, const WlanGridScenario& sc) {
    std::vector<std::vector<StationFigures>> ours, refs;
    for (auto seed : kSeeds) {
        ours.push_back(run_one(sc, seed, false));
        refs.push_back(run_one(sc, seed, true));
    }
    std::printf("\n== %s: %zu stations, %zu seeds, window [%g, %g) s\n", row, sc.stations.size(), kSeeds.size(),
                kWarmup, kEnd);
    std::printf("%-6s %-28s %16s %16s %12s %12s %s\n", "node", "figure", "ours", "reference MAC", "|diff|",
                "band", "");
    for (std::size_t i = 0; i < sc.stations.size(); ++i) {
        for (const auto& fig : kFigures) {
            std::vector<double> o, r;
            for (std::size_t k = 0; k < kSeeds.size(); ++k) {
                o.push_back(ours[k][i].*fig.field);
                r.push_back(refs[k][i].*fig.field);
            }
            const Spread so = spread(o), sr = spread(r);
            if (so.mean == 0.0 && sr.mean == 0.0) continue;
            const double se = std::sqrt((so.sd * so.sd + sr.sd * sr.sd) / static_cast<double>(kSeeds.size()));
            const double band = std::max({4.0 * se, fig.rel_floor * std::abs(sr.mean), fig.abs_floor});
            const double diff = std::abs(so.mean - sr.mean);
            std::printf("%-6s %-28s %16.9g %16.9g %12.4g %12.4g %s\n", sc.stations[i].name.c_str(), fig.name,
                        so.mean, sr.mean, diff, band, diff <= band ? "" : "DIFFERS");
            if (std::getenv("NETLAB_GRID_PER_SEED") != nullptr) {
                std::printf("         per seed, ours / reference MAC:");
                for (std::size_t k = 0; k < kSeeds.size(); ++k) std::printf("  %.6g / %.6g", o[k], r[k]);
                std::printf("\n");
            }
            INFO(row << ": " << sc.stations[i].name << " " << fig.name << ": ours " << so.mean
                     << ", the reference's MAC " << sr.mean << ", band " << band);
            CHECK(diff <= band);
        }
    }
    std::fflush(stdout);
}

WlanGridStation station(const char* name, std::int64_t addr, std::int64_t dest, double x, std::string ia,
                        double start) {
    return WlanGridStation{name, addr, dest, x, std::move(ia), start};
}
constexpr double kSilent = 1000.0;

}  // namespace

// 1. W40's and W32's probe point: one sender, one MSDU every 800 us, more than the station can
//    carry once every frame is followed by a contention window. The buffer fills and overflows.
TEST_CASE("grid 1: one sender past saturation, one MSDU every 800 us", "[grid][grid1]") {
    WlanGridScenario sc;
    sc.stations = {station("a", 1, 2, 0.0, "constant (0.0008)", 0.1),
                   station("b", 2, 1, 10.0, "constant (1)", kSilent)};
    compare("grid 1", sc);
}

// 2. Traffic both ways, periodic, b's arrivals 300 us into a's exchange: b receives a's frame,
//    answers it, and has a frame of its own queued - the path of finding W31.
TEST_CASE("grid 2: both ways, every 2 ms, b's arrival inside a's exchange", "[grid][grid2]") {
    WlanGridScenario sc;
    sc.stations = {station("a", 1, 2, 0.0, "constant (0.002)", 0.1),
                   station("b", 2, 1, 10.0, "constant (0.002)", 0.1003)};
    compare("grid 2", sc);
}

// 3. Both ways, Poisson, about half the channel each way.
TEST_CASE("grid 3: both ways, Poisson, 2 ms mean", "[grid][grid3]") {
    WlanGridScenario sc;
    sc.stations = {station("a", 1, 2, 0.0, "exponential (0.002)", 0.1),
                   station("b", 2, 1, 10.0, "exponential (0.002)", 0.1)};
    compare("grid 3", sc);
}

// 4. Both ways past saturation: every station always has a frame and always answers one.
TEST_CASE("grid 4: both ways past saturation, every 800 us", "[grid][grid4]") {
    WlanGridScenario sc;
    sc.stations = {station("a", 1, 2, 0.0, "constant (0.0008)", 0.1),
                   station("b", 2, 1, 10.0, "constant (0.0008)", 0.1004)};
    compare("grid 4", sc);
}

// 5. Three senders to one receiver, Poisson: contention and collisions between backoffs.
TEST_CASE("grid 5: three senders to one receiver, Poisson, 3 ms mean each", "[grid][grid5]") {
    WlanGridScenario sc;
    sc.stations = {station("a", 1, 2, 0.0, "exponential (0.003)", 0.1),
                   station("b", 2, 1, 10.0, "constant (1)", kSilent),
                   station("c", 3, 2, 5.0, "exponential (0.003)", 0.1),
                   station("d", 4, 2, 15.0, "exponential (0.003)", 0.1)};
    compare("grid 5", sc);
}

// 6. Three stations in a ring, a to b, b to c, c to a, Poisson: every station both sends and
//    answers, under contention. At a 2.5 ms mean each (about 80 % of the channel with the
//    collisions) the row sat at the edge of saturation and a single seed's queue could run away
//    on either MAC - per-run delay means from 0.02 to 0.27 s on both sides, measured 2026-12-25 -
//    so it could not tell anything apart; 3.5 ms keeps it below.
TEST_CASE("grid 6: a ring of three, Poisson, 3.5 ms mean each", "[grid][grid6]") {
    WlanGridScenario sc;
    sc.stations = {station("a", 1, 2, 0.0, "exponential (0.0035)", 0.1),
                   station("b", 2, 3, 10.0, "exponential (0.0035)", 0.1),
                   station("c", 3, 1, 5.0, "exponential (0.0035)", 0.1)};
    compare("grid 6", sc);
}

// 0. The first frame of a run, offered inside the first DIFS (findings W14 and W31). Neither MAC
//    finds the medium idle then - the reference's NAV starts at zero and its MEDIUM_IS_IDLE wants a
//    DIFS after the NAV (`wlan_mac.pr.c:220-225`) - so IDLE defers (`:7554`), and the deference's
//    last branch asks for a backoff (`:6490-6498`). What is compared is exact, per seed: whether a
//    backoff was drawn before the first frame, how many slots, and the frame's media access delay,
//    which must be what is left of the DIFS plus those slots. The MSDU is offered at 10 us, not at
//    zero: the reference's higher-layer interface refuses a stream interrupt that arrives before
//    its own initialisation has run ("state 'idle' has no transition for this interrupt"), which
//    is a fact about the interface, not the MAC. Only the draws written up to the first frame's
//    media access delay are counted: a frame sent early enough is acknowledged within the run, and
//    its contention window draws again (seed 3846's reference run does, at 4 slots).
TEST_CASE("grid 0: a first frame offered inside the first DIFS", "[grid][grid0]") {
    WlanGridScenario sc;
    sc.stations = {station("a", 1, 2, 0.0, "constant (0.01)", 10e-6),
                   station("b", 2, 1, 10.0, "constant (1)", kSilent)};
    for (const std::uint64_t seed : kSeeds) {
        std::vector<double> draws[2], mads[2];
        for (int refmac = 0; refmac < 2; ++refmac) {
            auto shared = std::make_unique<wireless::WirelessShared>();
            process::Network net({.seed = seed, .partitions = 1, .threads = 1});
            auto built = refmac ? validate::build_wlan_grid_refmac(net, *shared, sc)
                                : validate::build_wlan_grid_native(net, *shared, sc);
            REQUIRE(built.has_value());
            REQUIRE(net.run_until(SimTime::from_seconds(0.0008)).has_value());
            for (const auto& e : net.errors()) UNSCOPED_INFO((refmac ? "reference MAC" : "ours") << ": " << e.message);
            REQUIRE(net.errors().empty());
            const auto mac = (*built)[0].mac;
            SimTime first_frame = SimTime::from_seconds(1.0);
            if (const auto* s = net.local_stat(mac, wireless::stat::kMediaAccessDelay))
                for (const auto& sm : *s) {
                    if (mads[refmac].empty()) first_frame = sm.time;
                    mads[refmac].push_back(sm.value);
                }
            if (const auto* s = net.local_stat(mac, wireless::stat::kBackoffSlots))
                for (const auto& sm : *s)
                    if (sm.time <= first_frame) draws[refmac].push_back(sm.value);
        }
        std::printf("grid 0, seed %llu: ours %zu draw(s)%s%g, MAD %g s; the reference's MAC %zu draw(s)%s%g, "
                    "MAD %g s\n",
                    static_cast<unsigned long long>(seed), draws[0].size(), draws[0].empty() ? "" : " of ",
                    draws[0].empty() ? 0.0 : draws[0].front(), mads[0].empty() ? -1.0 : mads[0].front(),
                    draws[1].size(), draws[1].empty() ? "" : " of ", draws[1].empty() ? 0.0 : draws[1].front(),
                    mads[1].empty() ? -1.0 : mads[1].front());
        std::fflush(stdout);
        INFO("seed " << seed);
        REQUIRE(mads[0].size() == 1);
        REQUIRE(mads[1].size() == 1);
        CHECK(draws[0].size() == draws[1].size());
        // The deference ends one DIFS - 50 us on the DSSS PHY - after zero, 40 us after the offer,
        // and each slot is 20 us, on both MACs.
        for (int k = 0; k < 2; ++k) {
            const double slots = draws[k].empty() ? 0.0 : draws[k].front();
            CHECK(mads[k].front() == Catch::Approx(40e-6 + slots * 20e-6).margin(1e-9));
        }
    }
}

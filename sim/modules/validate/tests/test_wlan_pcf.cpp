// The `wlan-pcf-vs-dcf` builder (src/case_wlan_pcf.cpp), run. PROVENANCE: ours.
//
// [pcf][smoke]: two seconds of one seed, which must run clean. [.pcf60]: the case's whole minute of
// one seed, timed, with the 21 statistics of sim/validation/cases/wlan-pcf-vs-dcf.md section 2
// reduced over [10 s, 60 s) and printed - what one run of the case costs and where it lands.
#include <chrono>
#include <cmath>
#include <cstdio>
#include <bit>
#include <cstdlib>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include <catch2/catch_test_macros.hpp>

#include "attr_dump.hpp"

#include "case_wlan_pcf.hpp"
#include "netlab/process/module.hpp"
#include "netlab/wireless/medium.hpp"

// The reference's WLAN MAC frees none of its run-long allocations (both termination blocks are
// empty, refport/ref/src/wlan_mac.pr.c:9159-9166, as is the interface's): the names src/main.cpp
// suppresses for the WLAN cases, and nothing of ours.
extern "C" const char* __lsan_default_suppressions();
extern "C" const char* __lsan_default_suppressions() {
    return "leak:wlan_mac_sv_init\n"
           "leak:wlan_mac_higher_layer_intf_sv_init\n"
           "leak:ref/src/wlan_mac.pr.c\n";
}

using namespace netlab;

namespace {

struct Run {
    std::unique_ptr<wireless::WirelessShared> shared = std::make_unique<wireless::WirelessShared>();
    std::unique_ptr<process::Network> net;
    std::vector<validate::WlanPcfNode> nodes;
    double wall_s = 0;
};

Run run(std::uint64_t seed, double until_s, bool trace = false, std::uint32_t threads = 1) {
    Run r;
    r.net = std::make_unique<process::Network>(process::NetworkConfig{.seed = seed, .partitions = 1, .threads = threads});
    auto built = validate::build_wlan_pcf_vs_dcf(*r.net, *r.shared);
    if (!built) FAIL("build: " << built.error().message);
    r.nodes = std::move(*built);
    if (trace) {
        // The reference MAC's own ODB trace (`wlan_trace_active`, wlan_mac.pr.c:4330), for debugging.
        r.net->set_debug_mode(true);
        r.net->enable_trace_label("wlan");
    }
    const auto t0 = std::chrono::steady_clock::now();
    const auto ok = r.net->run_until(SimTime::from_seconds(until_s), false);
    r.wall_s = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
    for (const auto& e : r.net->errors()) std::printf("error: %s\n", e.message.c_str());
    if (r.net->sim_ended())
        std::printf("ended at %.9f s: %s\n", r.net->end_time().seconds(), r.net->end_message().c_str());
    std::fflush(stdout);
    REQUIRE(ok.has_value());
    REQUIRE(r.net->errors().empty());
    REQUIRE_FALSE(r.net->sim_ended());
    return r;
}

struct Window {
    double n = 0, sum = 0;
    double mean() const { return n > 0 ? sum / n : std::nan(""); }
};
Window window(const std::vector<process::Sample>& s, double lo, double hi) {
    Window w;
    for (const auto& sm : s) {
        const double t = sm.time.seconds();
        if (t < lo || t >= hi || std::isnan(sm.value)) continue;
        w.n += 1;
        w.sum += sm.value;
    }
    return w;
}
Window local(const Run& r, process::ObjId m, std::string_view name, double lo, double hi) {
    if (const auto* s = r.net->local_stat(m, name)) return window(*s, lo, hi);
    return {};
}

}  // namespace

TEST_CASE("wlan-pcf-vs-dcf: two seconds of the nine nodes run clean", "[pcf][smoke]") {
    Run r = run(1415, 2.0);
    REQUIRE(r.nodes.size() == 9);
    std::printf("2 s, seed 1415: %llu events, %.1f s wall\n",
                static_cast<unsigned long long>(r.net->sim().events_executed()), r.wall_s);
    for (const auto& n : r.nodes) {
        const auto mad = local(r, n.dev.module("wireless_lan_mac"), "Wireless Lan.Media Access Delay (sec)", 0, 2);
        const auto rcv = local(r, n.dev.module("sink"), "Traffic Sink.Traffic Received (packets)", 0, 2);
        std::printf("  %-12s MAD %5.0f samples, mean %.6g s; sink %5.0f samples\n", n.name.c_str(), mad.n, mad.mean(),
                    rcv.n);
        CHECK(mad.n > 0);
    }
    std::fflush(stdout);
}

// Determinism (CONTRACT.md): the same seed at 1, 2 and 4 threads gives the same events and the same
// samples, bit for bit, in every series the case compares. One partition: the medium and every radio
// share one (WirelessShared), and the reference's WLAN MAC refuses a second (finding K50).
TEST_CASE("wlan-pcf-vs-dcf: two seconds give one result at every thread count", "[pcf][determinism]") {
    const auto series = [](const Run& r) {
        std::vector<std::vector<process::Sample>> out;
        for (const char* g : {"Wireless LAN.Load (bits/sec)", "Wireless LAN.Throughput (bits/sec)",
                              "Wireless LAN.Delay (sec)", "Wireless LAN.Media Access Delay (sec)"})
            out.push_back(r.net->global_stat(g));
        for (const auto& n : r.nodes)
            for (const char* l : {"Wireless Lan.Delay (sec)", "Wireless Lan.Media Access Delay (sec)"}) {
                const auto* s = r.net->local_stat(n.dev.module("wireless_lan_mac"), l);
                out.push_back(s != nullptr ? *s : std::vector<process::Sample>{});
            }
        return out;
    };
    const auto same = [](const std::vector<std::vector<process::Sample>>& a,
                         const std::vector<std::vector<process::Sample>>& b) {
        if (a.size() != b.size()) return false;
        for (std::size_t i = 0; i < a.size(); ++i) {
            if (a[i].size() != b[i].size()) return false;
            for (std::size_t j = 0; j < a[i].size(); ++j)
                if (a[i][j].time != b[i][j].time ||
                    std::bit_cast<std::uint64_t>(a[i][j].value) != std::bit_cast<std::uint64_t>(b[i][j].value))
                    return false;
        }
        return true;
    };
    // One Network at a time: the reference library's state is one per process, and a second
    // Network alive beside the first is refused (abort). So each run is reduced and dropped.
    const auto run_once = [&](std::uint32_t threads) {
        const Run r = run(1415, 2.0, false, threads);
        return std::pair{r.net->sim().events_executed(), series(r)};
    };
    const auto [events, ref] = run_once(1);
    std::size_t samples = 0;
    for (const auto& s : ref) samples += s.size();
    REQUIRE(samples > 1000);
    for (std::uint32_t threads : {2u, 4u}) {
        INFO("threads " << threads);
        const auto [e, got] = run_once(threads);
        CHECK(e == events);
        CHECK(same(got, ref));
    }
}

TEST_CASE("wlan-pcf-vs-dcf: one whole run, timed", "[.pcf60]") {
    const std::uint64_t seed = std::getenv("NETLAB_PCF_SEED") ? std::strtoull(std::getenv("NETLAB_PCF_SEED"), nullptr, 10)
                                                              : 1415;
    Run r = run(seed, 60.0);
    std::printf("60 s, seed %llu: %llu events, %.1f s wall\n", static_cast<unsigned long long>(seed),
                static_cast<unsigned long long>(r.net->sim().events_executed()), r.wall_s);
    constexpr double lo = 10.0, hi = 60.0;
    for (const char* g : {"Wireless LAN.Load (bits/sec)", "Wireless LAN.Throughput (bits/sec)"}) {
        const auto w = window(r.net->global_stat(g), lo, hi);
        std::printf("  %-40s sum/time %.6g (%0.f samples)\n", g, w.sum / (hi - lo), w.n);
    }
    for (const char* g : {"Wireless LAN.Delay (sec)", "Wireless LAN.Media Access Delay (sec)"}) {
        const auto w = window(r.net->global_stat(g), lo, hi);
        std::printf("  %-40s mean %.6g (%0.f samples)\n", g, w.mean(), w.n);
    }
    for (const auto& n : r.nodes) {
        const auto mac = n.dev.module("wireless_lan_mac");
        const auto d = local(r, mac, "Wireless Lan.Delay (sec)", lo, hi);
        const auto m = local(r, mac, "Wireless Lan.Media Access Delay (sec)", lo, hi);
        std::printf("  %-12s delay %.6g (%0.f)  media access delay %.6g (%0.f)\n", n.name.c_str(), d.mean(), d.n,
                    m.mean(), m.n);
    }
    std::fflush(stdout);
}

// The reference MAC's own trace up to NETLAB_PCF_TRACE_UNTIL seconds (default 0.1), for debugging a
// run: every line `wlan_mac` prints through op_prg_odb_print_major/minor, tagged with time and module.
TEST_CASE("wlan-pcf-vs-dcf: the reference MAC's trace", "[.pcftrace]") {
    const char* u = std::getenv("NETLAB_PCF_TRACE_UNTIL");
    const double until = u != nullptr ? std::atof(u) : 0.1;
    Run r = run(1415, until, true);
    for (const auto& line : r.net->logs()) std::printf("%s\n", line.c_str());
}

// What the builder set on every node, for sim/tools/opnet/probes/ntm_attr_check.py (hidden; the
// paths come from NL_ATTR_PATHS, see tests/attr_dump.hpp).
TEST_CASE("the builder's node attributes, printed for the .nt.m check", "[.attr-dump]") {
    process::Network net(process::NetworkConfig{.seed = 1415, .partitions = 1, .threads = 1});
    wireless::WirelessShared shared;
    auto built = validate::build_wlan_pcf_vs_dcf(net, shared);
    REQUIRE(built);
    const auto paths = validate::testing::attr_dump_paths();
    REQUIRE_FALSE(paths.empty());
    for (const auto& n : *built) validate::testing::dump_node_attrs(net, n.name, n.dev, paths);
    std::fflush(stdout);
}

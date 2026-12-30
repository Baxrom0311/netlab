// The reference's WLAN-11e_study (src/case_wlan_11e.cpp), run on its own 802.11e MAC. PROVENANCE: ours.
//
// [w11e][smoke]: two seconds of one seed, which must run clean, with every station's MAC the
// reference's wlan_mac_hcf and every station delivering to its pair. [w11e][determinism]: the same
// two seconds at 1, 2 and 4 threads, bit for bit. No reference figure is compared: nothing of the
// reference has been captured for this scenario. The stations stand still for the scenario's first
// three minutes (WLAN-11e_study.trj), so two seconds exercise the HCF MAC and not roaming.
#include <bit>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include <catch2/catch_test_macros.hpp>

#include "case_wlan_11e.hpp"
#include "netlab/process/module.hpp"
#include "netlab/wireless/medium.hpp"

// The reference's WLAN MACs free none of their run-long allocations: wlan_mac.pr.c:9159-9166 and
// the HCF MAC's "No Termination Block" (wlan_mac_hcf.pr.c:13721), as src/main.cpp suppresses them,
// and nothing of ours.
extern "C" const char* __lsan_default_suppressions();
extern "C" const char* __lsan_default_suppressions() {
    return "leak:wlan_mac_sv_init\n"
           "leak:wlan_mac_higher_layer_intf_sv_init\n"
           "leak:ref/src/wlan_mac.pr.c\n"
           "leak:wlan_hcf_sv_init\n"
           "leak:ref/src/wlan_mac_hcf.pr.c\n";
}

using namespace netlab;

namespace {

struct Run {
    std::unique_ptr<wireless::WirelessShared> shared = std::make_unique<wireless::WirelessShared>();
    std::unique_ptr<process::Network> net;
    std::vector<validate::Wlan11eNode> nodes;
    double wall_s = 0;
};

Run run(std::uint64_t seed, double until_s, std::uint32_t threads = 1) {
    Run r;
    r.net = std::make_unique<process::Network>(process::NetworkConfig{.seed = seed, .partitions = 1, .threads = threads});
    auto built = validate::build_wlan_11e_study(*r.net, *r.shared);
    if (!built) FAIL("build: " << built.error().message);
    r.nodes = std::move(*built);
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
Window local(const Run& r, process::ObjId m, std::string_view name) {
    Window w;
    if (const auto* s = r.net->local_stat(m, name))
        for (const auto& sm : *s)
            if (!std::isnan(sm.value)) {
                w.n += 1;
                w.sum += sm.value;
            }
    return w;
}

}  // namespace

TEST_CASE("WLAN-11e_study: two seconds of the eleven nodes run clean on the HCF MAC", "[w11e][smoke]") {
    Run r = run(1415, 2.0);
    REQUIRE(r.nodes.size() == 11);
    std::printf("2 s, seed 1415: %llu events, %.1f s wall\n",
                static_cast<unsigned long long>(r.net->sim().events_executed()), r.wall_s);
    for (const auto& n : r.nodes) {
        const process::ObjId mac = n.dev.module("wireless_lan_mac");
        // wlan_dispatch.pr.c:153-166 creates "wlan_mac_hcf" when `HCF Parameters` / `Status` is
        // "Supported", "wlan_mac" otherwise: the nQAP is the only node of the eleven without it.
        // The root is slot 0; the child wlan_dispatch creates is slot 1, generation 1 (as
        // refport/tests/test_wlan_mac.cpp reads it).
        std::string child;
        if (const auto* m = r.net->module(mac); m != nullptr)
            if (const auto* pr = m->process(process::ProHandle{mac, 1, 1})) child = pr->fsm().model;
        const auto mad = local(r, mac, "Wireless Lan.Media Access Delay (sec)");
        const auto dly = local(r, mac, "Wireless Lan.Delay (sec)");
        const auto rcv = local(r, n.dev.module("sink"), "Traffic Sink.Traffic Received (packets)");
        std::printf("  %-28s %-12s MAD %4.0f samples, mean %.6g s; delay %4.0f, mean %.6g s; sink %4.0f\n",
                    n.name.c_str(), child.empty() ? "?" : child.c_str(), mad.n, mad.mean(), dly.n,
                    dly.mean(), rcv.n);
        CHECK(child == (n.name == "nQAP" ? "wlan_mac" : "wlan_mac_hcf"));
        if (n.name.find("QAP") == std::string::npos) {
            CHECK(mad.n > 0);
            CHECK(rcv.n > 0);
        }
    }
    std::fflush(stdout);
}

// Determinism (CONTRACT.md): the same seed at 1, 2 and 4 threads gives the same events and the same
// samples, bit for bit. One partition: the medium and every radio share one (WirelessShared), and
// the reference's WLAN MAC refuses a second (finding K50).
TEST_CASE("WLAN-11e_study: two seconds give one result at every thread count", "[w11e][determinism]") {
    const auto series = [](const Run& r) {
        std::vector<std::vector<process::Sample>> out;
        for (const char* g : {"Wireless LAN.Load (bits/sec)", "Wireless LAN.Throughput (bits/sec)",
                              "Wireless LAN.Delay (sec)", "Wireless LAN.Media Access Delay (sec)"})
            out.push_back(r.net->global_stat(g));
        for (const auto& n : r.nodes) {
            for (const char* l : {"Wireless Lan.Delay (sec)", "Wireless Lan.Media Access Delay (sec)",
                                  "Wireless Lan.AP Connectivity"}) {
                const auto* s = r.net->local_stat(n.dev.module("wireless_lan_mac"), l);
                out.push_back(s != nullptr ? *s : std::vector<process::Sample>{});
            }
            const auto* s = r.net->local_stat(n.dev.module("sink"), "Traffic Sink.Traffic Received (packets)");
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
        const Run r = run(1415, 2.0, threads);
        return std::pair{r.net->sim().events_executed(), series(r)};
    };
    const auto [events, ref] = run_once(1);
    std::size_t samples = 0;
    for (const auto& s : ref) samples += s.size();
    std::printf("1 thread: %llu events, %zu samples\n", static_cast<unsigned long long>(events), samples);
    REQUIRE(samples > 100);
    for (std::uint32_t threads : {2u, 4u}) {
        INFO("threads " << threads);
        const auto [e, got] = run_once(threads);
        CHECK(e == events);
        CHECK(same(got, ref));
    }
}

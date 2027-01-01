// The reference's WLAN-11e_study (src/case_wlan_11e.cpp), run on its own 802.11e MAC. PROVENANCE: ours.
//
// [w11e][smoke]: two seconds of one seed, which must run clean, with every station's MAC the
// reference's wlan_mac_hcf and every station delivering to its pair. [w11e][determinism]: the same
// two seconds at 1, 2 and 4 threads, bit for bit. No test compares a reference figure; the capture
// of 2026-12-31 is compared offline (sim/validation/cases/wlan-11e-study.md, sections 10 and 11).
// The stations stand still for the scenario's first three minutes (WLAN-11e_study.trj), so two
// seconds exercise the HCF MAC and not roaming.
// [w11e][moving]: 300 s, past the stations' first move, which must run clean and roam.
// [.w11e-full] and [.w11e-full-determinism]: the scenario's whole 720 s, once and at 1, 2 and 4
// threads (label `extended`, not `long`: CMakeLists.txt).
#include <bit>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <map>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include <catch2/catch_test_macros.hpp>

#include "attr_dump.hpp"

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

// The samples of a local statistic dated in [t0, t1).
double count_in(const Run& r, process::ObjId m, std::string_view name, double t0, double t1) {
    double n = 0;
    if (const auto* s = r.net->local_stat(m, name))
        for (const auto& sm : *s)
            if (!std::isnan(sm.value) && sm.time.seconds() >= t0 && sm.time.seconds() < t1) n += 1;
    return n;
}

// `Wireless Lan.AP Connectivity` as the BSS ids a MAC recorded, in order, each with the time it was
// first recorded: wlan_mac_hcf.pr.c:12644 and :12978 write the BSS joined, :10520 and :12685
// WLANC_AP_UNCONNECTED (-1).
std::string connectivity(const Run& r, process::ObjId mac) {
    std::string out;
    double last = std::nan("");
    if (const auto* s = r.net->local_stat(mac, "Wireless Lan.AP Connectivity"))
        for (const auto& sm : *s)
            if (!std::isnan(sm.value) && sm.value != last) {
                char b[64];
                std::snprintf(b, sizeof b, "%s%g@%.3f", out.empty() ? "" : " ", sm.value, sm.time.seconds());
                out += b;
                last = sm.value;
            }
    return out;
}

// The stations stand still until 180 s (WLAN-11e_study.trj): each node's packets received, media
// access delay samples and AP connectivity, before and after that instant. Returns the number of
// stations whose MAC recorded more than one BSS id.
int report(const Run& r, double until_s) {
    int changed = 0;
    std::printf("%-28s %21s %21s  %s\n", "", "sink rcvd <180|>=180", "MAD n <180|>=180", "AP connectivity");
    for (const auto& n : r.nodes) {
        const process::ObjId mac = n.dev.module("wireless_lan_mac");
        const process::ObjId sink = n.dev.module("sink");
        const char* rc = "Traffic Sink.Traffic Received (packets)";
        const char* md = "Wireless Lan.Media Access Delay (sec)";
        const std::string conn = connectivity(r, mac);
        std::printf("%-28s %10.0f|%-10.0f %10.0f|%-10.0f  %s\n", n.name.c_str(), count_in(r, sink, rc, 0, 180),
                    count_in(r, sink, rc, 180, until_s + 1), count_in(r, mac, md, 0, 180),
                    count_in(r, mac, md, 180, until_s + 1), conn.c_str());
        if (n.name.find("QAP") == std::string::npos && conn.find(' ') != std::string::npos) ++changed;
    }
    std::fflush(stdout);
    return changed;
}

using Series = std::vector<std::vector<process::Sample>>;

Series series(const Run& r) {
    Series out;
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
}

bool same(const Series& a, const Series& b) {
    if (a.size() != b.size()) return false;
    for (std::size_t i = 0; i < a.size(); ++i) {
        if (a[i].size() != b[i].size()) return false;
        for (std::size_t j = 0; j < a[i].size(); ++j)
            if (a[i][j].time != b[i][j].time ||
                std::bit_cast<std::uint64_t>(a[i][j].value) != std::bit_cast<std::uint64_t>(b[i][j].value))
                return false;
    }
    return true;
}

// Determinism (CONTRACT.md), for a run of until_s: the same seed at 1, 2 and 4 threads gives the
// same events and the same samples, bit for bit. One partition: the medium and every radio share
// one (WirelessShared), and the reference's WLAN MAC refuses a second (finding K50). One Network at
// a time: the reference library's state is one per process, and a second Network alive beside the
// first is refused (abort). So each run is reduced and dropped.
void check_determinism(double until_s) {
    const auto run_once = [&](std::uint32_t threads) {
        const Run r = run(1415, until_s, threads);
        std::printf("%u thread(s): %.1f s wall\n", threads, r.wall_s);
        return std::pair{r.net->sim().events_executed(), series(r)};
    };
    const auto [events, ref] = run_once(1);
    std::size_t samples = 0;
    for (const auto& s : ref) samples += s.size();
    std::printf("%g s, 1 thread: %llu events, %zu samples\n", until_s, static_cast<unsigned long long>(events),
                samples);
    std::fflush(stdout);
    REQUIRE(samples > 100);
    for (std::uint32_t threads : {2u, 4u}) {
        INFO("threads " << threads);
        const auto [e, got] = run_once(threads);
        CHECK(e == events);
        CHECK(same(got, ref));
    }
}

}  // namespace

// Finding W64. WLAN-11e_study.nt.m sets `Buffer Size` to 2 024 000 bits on the three access points
// only (a big-endian 32-bit 2024000 inside the records of `QAP with Reversed AC Config`, `QAP with
// Default AC Config` and `nQAP`, and nowhere else); the eight stations keep the node model's
// default, wlan_dispatch.pr.m's 256 000 (wlan_station_adv has no value of its own). The buffer
// bounds what a station holds while it scans for a new AP (wlan_mac_hcf.pr.c:2466-2471).
TEST_CASE("WLAN-11e_study: each node's buffer is the .nt.m's, 2 024 000 bits at an access point and 256 000 at a station",
          "[w11e][smoke]") {
    process::Network net(process::NetworkConfig{.seed = 1415, .partitions = 1, .threads = 1});
    wireless::WirelessShared shared;
    auto built = validate::build_wlan_11e_study(net, shared);
    REQUIRE(built);
    REQUIRE(built->size() == 11);
    for (const auto& n : *built) {
        INFO(n.name);
        const auto c = net.attr(n.dev.module("wireless_lan_mac"), "Wireless LAN Parameters");
        REQUIRE(c);
        REQUIRE(std::holds_alternative<process::ObjId>(*c));
        const auto& rows = net.object(std::get<process::ObjId>(*c)).children;
        REQUIRE_FALSE(rows.empty());
        const auto b = net.attr(rows.front(), "Buffer Size");
        REQUIRE(b);
        REQUIRE(std::holds_alternative<std::int64_t>(*b));
        CHECK(std::get<std::int64_t>(*b) == (n.name.find("QAP") != std::string::npos ? 2024000 : 256000));
    }
}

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

TEST_CASE("WLAN-11e_study: two seconds give one result at every thread count", "[w11e][determinism]") {
    check_determinism(2.0);
}

// Past the stations' first move (180 s, WLAN-11e_study.trj): 120 s later they are 1600 m east, beside
// the QAP of BSS 2 and 1600 m from the nQAP they started with. Roaming is exercised: a station that
// scans hears the other stations' frames on overlapping channels, which the wlan_power stage
// promotes to valid and marks as a neighbour BSS's (wlan_power.ps.c:194-201).
//
// And they find the next AP. In every one of the reference's 20 seeds (the capture,
// sim/tools/opnet/probes/wlan-11e-study/ref-roam.txt) each of the eight stations has joined BSS 2 by
// 274.2 s, by the beacon-based scan of wlan_mac_hcf.pr.c:10504-10542 and :12940-12990.
TEST_CASE("WLAN-11e_study: 300 s, past the stations' first move, run clean", "[w11e][moving]") {
    Run r = run(1415, 300.0);
    std::printf("300 s, seed 1415: %llu events, %.1f s wall\n",
                static_cast<unsigned long long>(r.net->sim().events_executed()), r.wall_s);
    const int changed = report(r, 300.0);
    CHECK(changed > 0);
    for (const auto& n : r.nodes) {
        // W65: every delay is a time, never OPC_DBL_INVALID's -3e100. A frame a station recovers
        // after a roam is a segment made before it (wlan_mac_hcf.pr.c:11262-11268); the reference
        // stamps a packet when it is created, so its delay is measured from then. In this seed the
        // Default QAP forwards the first such frame at 243.42 s.
        if (const auto* s = r.net->local_stat(n.dev.module("wireless_lan_mac"), "Wireless Lan.Delay (sec)")) {
            int bad = 0;
            for (const auto& sm : *s)
                if (!std::isnan(sm.value) && !(sm.value >= 0.0 && sm.value < 1e6)) ++bad;  // NaN: Undefined
            INFO(n.name << ": delay samples that are not a time");
            CHECK(bad == 0);
        }
        if (n.name.find("QAP") != std::string::npos) {
            // The access points send nothing (`Traffic Generation Parameters` "None"): their
            // `Wireless Lan.Load` is 0 over both windows in every one of the reference's 20 seeds
            // (the capture's ref.samples).
            double sent = 0;
            if (const auto* s = r.net->local_stat(n.dev.module("wireless_lan_mac"), "Wireless Lan.Load (bits/sec)"))
                for (const auto& sm : *s)
                    if (sm.value > 0) sent += sm.value;
            INFO(n.name);
            CHECK(sent == 0);
            continue;
        }
        const std::string conn = connectivity(r, n.dev.module("wireless_lan_mac"));
        INFO(n.name << ": " << conn);
        CHECK(conn.rfind(" 2@") != std::string::npos);
        // Finding W63: each station loses BSS 1 on the beacon the reference loses it on. The
        // reference's own times in this seed (the capture's NLVC11s1415 series, 2026-12-31), which
        // geometry alone predicts to the beacon once distances are measured on the earth
        // (sim/tools/opnet/probes/wlan-11e-study/w63_earth.py): four beacons in a row under -95 dBm,
        // the -1 written when the fourth ends. Within one beacon interval (0.02 s), because the -1
        // may be written at the next event of the MAC rather than at that beacon's end.
        static const std::map<std::string, double> kRefLoss = {
            {"Voice-1", 266.02065118304222},      {"Voice-2", 253.98185128144178},
            {"Video-1", 238.96065118262246},      {"Video-2", 274.18065118379172},
            {"Background-1", 229.53015846438038}, {"Best Effort-1", 230.82065118347631},
            {"Best Effort-2", 244.28065118357179}, {"Background-2", 251.64203157500992}};
        double lost = std::nan("");
        if (const auto* s = r.net->local_stat(n.dev.module("wireless_lan_mac"), "Wireless Lan.AP Connectivity"))
            for (const auto& sm : *s)
                if (sm.value == -1.0) {
                    lost = sm.time.seconds();
                    break;
                }
        const auto want = kRefLoss.find(n.name);
        REQUIRE(want != kRefLoss.end());
        INFO(n.name << " lost BSS 1 at " << lost << ", the reference at " << want->second);
        CHECK(std::abs(lost - want->second) < 0.02);
    }
}

// The scenario's whole duration, 720 s (WLAN-11e_study.seq), and its determinism. Registered with
// the label `extended` (CMakeLists.txt), not `long`, which would triple that gate.
TEST_CASE("WLAN-11e_study: the whole 720 s run clean", "[.w11e-full]") {
    Run r = run(1415, 720.0);
    std::printf("720 s, seed 1415: %llu events, %.1f s wall\n",
                static_cast<unsigned long long>(r.net->sim().events_executed()), r.wall_s);
    const int changed = report(r, 720.0);
    CHECK(changed > 0);
}

TEST_CASE("WLAN-11e_study: the whole 720 s give one result at every thread count", "[.w11e-full-determinism]") {
    check_determinism(720.0);
}

// Our side of the comparison with the reference's capture (sim/tools/opnet/probes/wlan-11e-study/):
// one seed's 48 series, in the layout and order the capture's op_cvov exports have (cap11e.sh
// `PAT`), so that one reducer reads both sides (reduce11e.py). NL11E_SEED, NL11E_OUT (the
// directory seed-<seed>/ser<i>.txt goes under) and, optionally, NL11E_DUR (default 720 s).
TEST_CASE("WLAN-11e_study: one seed's series, written as the reference's export", "[.w11e-seed]") {
    const char* seed_s = std::getenv("NL11E_SEED");
    const char* out_s = std::getenv("NL11E_OUT");
    REQUIRE(seed_s != nullptr);
    REQUIRE(out_s != nullptr);
    const std::uint64_t seed = std::strtoull(seed_s, nullptr, 10);
    const double dur = std::getenv("NL11E_DUR") != nullptr ? std::strtod(std::getenv("NL11E_DUR"), nullptr) : 720.0;
    Run r = run(seed, dur);
    std::printf("seed %llu, %g s: %llu events, %.1f s wall\n", static_cast<unsigned long long>(seed), dur,
                static_cast<unsigned long long>(r.net->sim().events_executed()), r.wall_s);
    const std::filesystem::path dir = std::filesystem::path(out_s) / ("seed-" + std::to_string(seed));
    std::filesystem::create_directories(dir);
    int ser_index = 0;
    const auto write = [&](const std::string& name, const std::vector<process::Sample>* s) {
        ++ser_index;
        std::FILE* f = std::fopen((dir / ("ser" + std::to_string(ser_index) + ".txt")).c_str(), "w");
        REQUIRE(f != nullptr);
        std::fprintf(f, "Hierarchical name\t%s\nNumber of values\t%zu\nSim time\tValue\n", name.c_str(),
                     s != nullptr ? s->size() : std::size_t{0});
        if (s != nullptr)
            for (const auto& sm : *s) {
                if (std::isnan(sm.value))
                    std::fprintf(f, "%.17g\tUndefined\n", sm.time.seconds());
                else
                    std::fprintf(f, "%.17g\t%.17g\n", sm.time.seconds(), sm.value);
            }
        std::fprintf(f, "%.17g\tVector end\n", dur);
        std::fclose(f);
    };
    for (const char* g : {"Wireless LAN.Load (bits/sec)", "Wireless LAN.Throughput (bits/sec)", "Wireless LAN.Delay (sec)",
                          "Wireless LAN.Media Access Delay (sec)"}) {
        const auto v = r.net->global_stat(g);
        write(g, &v);
    }
    for (const auto& n : r.nodes)
        for (const char* l : {"Wireless Lan.Load (bits/sec)", "Wireless Lan.Throughput (bits/sec)", "Wireless Lan.Delay (sec)",
                              "Wireless Lan.AP Connectivity"})
            write(n.name + "." + l, r.net->local_stat(n.dev.module("wireless_lan_mac"), l));
    CHECK(ser_index == 48);
    report(r, dur);
}

// What the builder set on every node, for sim/tools/opnet/probes/ntm_attr_check.py (hidden; the
// paths come from NL_ATTR_PATHS, see tests/attr_dump.hpp).
TEST_CASE("the builder's node attributes, printed for the .nt.m check", "[.attr-dump]") {
    process::Network net(process::NetworkConfig{.seed = 1415, .partitions = 1, .threads = 1});
    wireless::WirelessShared shared;
    auto built = validate::build_wlan_11e_study(net, shared);
    REQUIRE(built);
    const auto paths = validate::testing::attr_dump_paths();
    REQUIRE_FALSE(paths.empty());
    for (const auto& n : *built) validate::testing::dump_node_attrs(net, n.name, n.dev, paths);
    std::fflush(stdout);
}

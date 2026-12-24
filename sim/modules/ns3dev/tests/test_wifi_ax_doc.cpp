// sim/docs/ns3dev.md, "The test": an IP host, an ns-3.46 802.11ax access point and station, and a
// second IP host, built from a network document and run on the process graph - against native
// ns-3.46 for the wireless leg, and across partitions and threads.
#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <map>
#include <sstream>
#include <string>
#include <tuple>
#include <vector>

#include <unistd.h>

#include "bss_document.hpp"
#include "native_bss.hpp"
#include "netlab/model/io.hpp"
#include "netlab/ns3host/world.hpp"
#include "netlab/registry/instantiate.hpp"

using namespace netlab;
using namespace ns3dev_test;

// The reference's models in the two IP hosts keep what they allocate for the life of the run,
// as they do in every binary that runs them (refport/tests/test_ip_encap_v4.cpp says where each
// is allocated): ip_traf_gen's ICI (ref/src/ip_traf_gen.pr.c:139) and flow table (:214),
// ip_encap_v4's and the address package's tables. The names are the reference's procedures, so
// an allocation of ours, or of ns-3's, is still checked.
extern "C" const char* __lsan_default_suppressions();
extern "C" const char* __lsan_default_suppressions() {
    return "leak:ip_traf_gen_dispatcher_sv_init\n"
           "leak:ip_traf_gen_packet_flow_info_read\n"
           "leak:ip_encap_v4\n"
           "leak:ip_address_pkg_init\n";
}

namespace {

// The process id is in the name: two build trees' suites run at once on one machine (a GCC and a
// Clang tree under ctest -j, 2026-12-24) and, with a fixed name, each test read the other's trace
// and failed its determinism case with every statistic equal.
std::string temp_path(const std::string& name) {
    const char* dir = std::getenv("TMPDIR");
    return (std::filesystem::path(dir != nullptr ? dir : "/tmp") /
            (std::to_string(::getpid()) + "-" + name))
        .string();
}

std::vector<std::string> read_lines(const std::string& path) {
    std::ifstream f(path);
    std::vector<std::string> out;
    for (std::string line; std::getline(f, line);) out.push_back(line);
    return out;
}

struct Hosted {
    bool ok = false;
    std::vector<std::string> errors;
    std::uint32_t partitions = 0, threads = 0;
    std::uint64_t events = 0;
    std::vector<std::string> trace;
    // every sample of every statistic of every module, keyed by "<module>|<statistic>"
    std::map<std::string, std::vector<process::Sample>> stats;

    const std::vector<process::Sample>& stat(const std::string& module, const std::string& name) const {
        static const std::vector<process::Sample> none;
        auto it = stats.find(module + "|" + name);
        return it == stats.end() ? none : it->second;
    }
    // Sum of the samples written in [from, to) - each rate sample is a size followed by a zero.
    double sum(const std::string& module, const std::string& name, double from_s, double to_s) const {
        double t = 0;
        for (const auto& s : stat(module, name))
            if (s.time >= SimTime::from_seconds(from_s) && s.time < SimTime::from_seconds(to_s)) t += s.value;
        return t;
    }
};

// The document goes through the file format, as `netlab run` reads it, before it is built.
Hosted run_document(const DocParams& p, std::uint32_t partitions = 1, std::uint32_t threads = 1) {
    Hosted out;
    auto bytes = model::write(bss_document(p));
    if (!bytes) FAIL(bytes.error().to_string());
    auto doc = model::load(*bytes);
    if (!doc) FAIL(doc.error().to_string());
    auto inst = registry::instantiate(*doc, "", {.seed = 1, .partitions = partitions, .threads = threads});
    if (!inst) {
        out.errors.push_back(inst.error());
        return out;
    }
    out.partitions = inst->partitions;
    process::Network& net = *inst->network;
    out.ok = net.run_until(SimTime::from_seconds(p.duration_s)).has_value();
    out.threads = net.sim().effective_threads();
    out.events = net.sim().events_executed();
    for (const auto& e : net.errors()) out.errors.push_back(e.message);
    for (const process::ObjId id : net.objects_of(process::ObjType::Processor))
        if (const process::ProcessorModule* mod = net.module(id))
            for (const auto& st : mod->stats()) out.stats[mod->hname() + "|" + st.name] = st.samples;
    inst->network.reset();  // the access point's world is destroyed with its process: the file is closed
    if (!p.trace_file.empty()) out.trace = read_lines(p.trace_file);
    return out;
}

ns3dev_native::Run run_native(const DocParams& p) {
    ns3dev_native::Run out;
    ns3dev_bss::BssConfig c;
    c.ssid = p.ssid;
    c.rate_manager = p.rate_control;
    c.stations.push_back({p.distance_m, 0, 0});
    ns3dev_native::Traffic t;
    t.msdu_bytes = static_cast<std::uint32_t>(p.payload_bytes + 20);
    t.interval_s = p.interarrival_s;
    t.start_s = p.first_arrival_s;
    t.stop_s = p.duration_s;
    ns3dev_bss::Bss bss;
    netlab::ns3host::NativeWorld w;
    w.run_in([&] { ns3dev_native::Build(bss, c, t, out); });
    w.run();
    w.destroy();
    return out;
}

const std::string kGroup = "802.11ax (ns-3).";

// The #297 step-3 gate's native ns-3.46 figures (sim/modules/ns3host/tests/test_wifi.cpp, kNative;
// ~/netlab-oracles/ns3/host-wifi/wifi_native, Release, GCC 15.2, run 2026-12-23): the model
// trace's line count and digest, the station's packets and bytes in [1, 2) s, the dominant MCS.
struct Gate {
    double distance_m;
    std::uint64_t lines, digest, rx_packets, rx_bytes;
    int mcs;
};
const Gate kGate[] = {
    {5, 14693, 0xc015a7e9cb6d1bc0ull, 9334, 14001000, 11},
    {20, 9072, 0xaa2ba0fe92684aeaull, 5675, 8512500, 7},
    {40, 5663, 0xffa3dc140e467d92ull, 3399, 5098500, 4},
};

int dominant(const std::vector<process::Sample>& mcs, double from_s, double to_s) {
    std::map<int, int> n;
    for (const auto& s : mcs)
        if (s.time >= SimTime::from_seconds(from_s) && s.time < SimTime::from_seconds(to_s)) ++n[int(s.value)];
    int best = -1, count = 0;
    for (const auto& [m, k] : n)
        if (k > count) best = m, count = k;
    return best;
}

}  // namespace

TEST_CASE("ns3dev: the document is a document: written and read back unchanged",
          "[ns3dev][doc]") {
    const model::Model doc = bss_document(DocParams{});
    auto bytes = model::write(doc);
    if (!bytes) FAIL(bytes.error().to_string());
    auto back = model::load(*bytes);
    if (!back) FAIL(back.error().to_string());
    CHECK(*back == doc);
    // The stream attributes are format minor 4's.
    CHECK(back->format_minor >= model::kStreamAttrsMinor);
    REQUIRE(back->streams.size() == 4);
    REQUIRE(back->streams[0].attrs.size() == 1);
    CHECK(back->streams[0].attrs[0].name == "ip addr index");
}

TEST_CASE("ns3dev: IP host to 802.11ax AP and station to IP host equals native ns-3.46 on the radio",
          "[ns3dev][native]") {
    for (const Gate& g : kGate) {
        INFO("distance " << g.distance_m << " m");
        DocParams p;
        p.distance_m = g.distance_m;
        p.trace_file = temp_path("ns3dev-wifi-" + std::to_string(int(g.distance_m)) + ".trace");
        const Hosted h = run_document(p);
        REQUIRE(h.errors.empty());
        REQUIRE(h.ok);
        const ns3dev_native::Run n = run_native(p);

        // Trace for trace: every PSDU on the air and every MSDU handed up, both ways.
        CHECK(h.trace.size() == n.lines.size());
        CHECK(h.trace == n.lines);
        // And both are the step-3 gate's native ns-3.46 trace, which had packet sockets and no IP.
        CHECK(n.lines.size() == g.lines);
        CHECK(ns3dev_native::digest(n.lines) == g.digest);
        CHECK(ns3dev_native::digest(h.trace) == g.digest);
        CHECK(n.rx_packets == g.rx_packets);
        CHECK(n.rx_bytes == g.rx_bytes);

        // Goodput, from the product's statistics. The station's MAC handed up the MSDUs - the IP
        // datagrams, 1500 bytes each; the IP host above it received their 1480-byte payloads.
        const double sta_bits = h.sum("hostB.wlan", kGroup + "Data Received (bits/sec)", 1.0, 2.0);
        CHECK(sta_bits == double(g.rx_bytes) * 8.0);
        const double ip_bits = h.sum("hostB.traf_gen", "IP Traffic Generator.Traffic Received (bits/sec)", 1.0, 2.0);
        CHECK(ip_bits == double(g.rx_packets) * 1480.0 * 8.0);
        // The MCS the access point sent its data at, and the one the station saw.
        CHECK(dominant(h.stat("ap.wlan", kGroup + "Tx MCS"), 1.0, 2.0) == g.mcs);
        CHECK(dominant(h.stat("hostB.wlan", kGroup + "Rx MCS"), 1.0, 2.0) == g.mcs);
        std::printf("ns3dev %g m: %.3f Mbit/s at the station's MAC, %.3f Mbit/s at its IP host, MCS %d, %zu lines\n",
                    g.distance_m, sta_bits / 1e6, ip_bits / 1e6, g.mcs, h.trace.size());
        std::filesystem::remove(p.trace_file);
    }
}

TEST_CASE("ns3dev: the document's run is the same across partitions and threads", "[ns3dev][determinism]") {
    DocParams p;
    p.duration_s = 1.0;
    p.trace_file = temp_path("ns3dev-det.trace");
    p.receiver_traf_gen = false;  // one ip_traf_gen, so that the network can be partitioned (K50)
    const Hosted base = run_document(p);
    REQUIRE(base.errors.empty());
    REQUIRE(base.partitions == 1);
    CHECK_FALSE(base.trace.empty());
    std::size_t compared = 0;
    for (const std::uint32_t parts : {1u, 2u, 4u})
        for (const std::uint32_t threads : {1u, 2u, 4u}) {
            INFO("partitions " << parts << ", threads " << threads);
            const Hosted r = run_document(p, parts, threads);
            REQUIRE(r.errors.empty());
            // hostA alone, and the BSS (ap and hostB, pinned by the zero-delay association) together.
            REQUIRE(r.partitions == std::min(parts, 2u));
            // The kernel has the partitions asked for, some of them empty, and a thread per
            // partition up to the threads asked for.
            REQUIRE(r.threads == std::min(threads, parts));
            CHECK(r.stats == base.stats);
            // The receiving IP host's own count, so the comparison is not vacuous above the radio.
            CHECK(r.stat("hostB.ip", "IP.Traffic Received (packets/sec)").size() > 1000);
            CHECK(r.trace == base.trace);
            CHECK(r.events == base.events);
            ++compared;
        }
    CHECK(compared == 9);
    std::filesystem::remove(p.trace_file);
}

TEST_CASE("ns3dev: what is not supported is refused by name", "[ns3dev][refuse]") {
    auto first_error = [](const DocParams& p) {
        DocParams q = p;
        q.duration_s = 0.01;
        const Hosted h = run_document(q);
        return h.errors.empty() ? std::string() : h.errors.front();
    };
    {
        DocParams p;
        p.sta_ssid = "elsewhere";
        const std::string e = first_error(p);
        CHECK(e.find("looks for SSID 'elsewhere'") != std::string::npos);
    }
    {
        DocParams p;
        p.rate_control = "ns3::AarfWifiManager";
        const std::string e = first_error(p);
        CHECK(e.find("Rate Control 'ns3::AarfWifiManager'") != std::string::npos);
    }
}

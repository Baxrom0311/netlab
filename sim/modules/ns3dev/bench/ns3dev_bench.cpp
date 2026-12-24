// Run time of the test document of sim/docs/ns3dev.md (IP host, ns-3.46 802.11ax access point and
// station, IP host) built from the file format and run on the process graph, against the same BSS
// with the gate's packet-socket traffic in a NativeWorld of this binary. "run" is the simulation
// alone (run_until; Simulator::Run); "all" adds loading the document or building the model, and
// destroying it. The digest of the radio's trace is printed so that a timing is never of a run
// that differs. The figures in sim/docs/ns3dev.md, "Cost", come from this, built optimised.
//
// Provenance: our own code.
//
// usage: netlab_ns3dev_bench [reps] [distance_m]
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

#include <unistd.h>

#include "bss_document.hpp"
#include "native_bss.hpp"
#include "netlab/model/io.hpp"
#include "netlab/ns3host/world.hpp"
#include "netlab/registry/instantiate.hpp"

using namespace netlab;
using Clock = std::chrono::steady_clock;

namespace {

double secs(Clock::time_point a, Clock::time_point b) { return std::chrono::duration<double>(b - a).count(); }

struct Best {
    double run = 1e30, all = 1e30;
    void add(double r, double a) {
        run = std::min(run, r);
        all = std::min(all, a);
    }
};

std::vector<std::string> read_lines(const std::string& path) {
    std::ifstream f(path);
    std::vector<std::string> out;
    for (std::string line; std::getline(f, line);) out.push_back(line);
    return out;
}

struct Result {
    std::uint64_t events = 0, digest = 0, lines = 0;
};

Result document(const ns3dev_test::DocParams& p, Best& b) {
    const auto t0 = Clock::now();
    auto bytes = model::write(ns3dev_test::bss_document(p));
    auto doc = model::load(*bytes);
    auto inst = registry::instantiate(*doc, "", {.seed = 1});
    if (!inst) {
        std::fprintf(stderr, "instantiate: %s\n", inst.error().c_str());
        std::exit(1);
    }
    process::Network& net = *inst->network;
    const auto t1 = Clock::now();
    if (!net.run_until(SimTime::from_seconds(p.duration_s))) {
        std::fprintf(stderr, "run failed\n");
        std::exit(1);
    }
    const auto t2 = Clock::now();
    Result r;
    r.events = net.sim().events_executed();
    inst->network.reset();
    const auto t3 = Clock::now();
    const auto lines = read_lines(p.trace_file);
    r.digest = ns3dev_native::digest(lines);
    r.lines = lines.size();
    b.add(secs(t1, t2), secs(t0, t3));
    return r;
}

Result native(const ns3dev_test::DocParams& p, Best& b) {
    const auto t0 = Clock::now();
    ns3dev_native::Run out;
    ns3dev_bss::BssConfig c;
    c.ssid = p.ssid;
    c.stations.push_back({p.distance_m, 0, 0});
    ns3dev_native::Traffic t;
    ns3dev_bss::Bss bss;
    ns3host::NativeWorld w;
    w.run_in([&] { ns3dev_native::Build(bss, c, t, out); });
    const auto t1 = Clock::now();
    w.run();
    const auto t2 = Clock::now();
    w.destroy();
    const auto t3 = Clock::now();
    b.add(secs(t1, t2), secs(t0, t3));
    return Result{0, ns3dev_native::digest(out.lines), out.lines.size()};
}

}  // namespace

int main(int argc, char** argv) {
    const int reps = argc > 1 ? std::atoi(argv[1]) : 5;
    ns3dev_test::DocParams p;
    if (argc > 2) p.distance_m = std::atof(argv[2]);
    const char* dir = std::getenv("TMPDIR");
    p.trace_file = (std::filesystem::path(dir != nullptr ? dir : "/tmp") /
                    (std::to_string(::getpid()) + "-ns3dev-bench.trace")).string();
    Best bd, bn;
    Result d{}, n{};
    for (int i = 0; i < reps; ++i) {
        d = document(p, bd);
        n = native(p, bn);
    }
    std::printf("distance %.1f m, best of %d\n", p.distance_m, reps);
    std::printf("document (IP hosts, kernel, hosted BSS)  run %.4f s  all %.4f s  kernel events %llu  radio %llu lines %016llx\n",
                bd.run, bd.all, static_cast<unsigned long long>(d.events), static_cast<unsigned long long>(d.lines),
                static_cast<unsigned long long>(d.digest));
    std::printf("native BSS (NativeWorld, packet sockets) run %.4f s  all %.4f s  radio %llu lines %016llx\n", bn.run,
                bn.all, static_cast<unsigned long long>(n.lines), static_cast<unsigned long long>(n.digest));
    std::filesystem::remove(p.trace_file);
    return d.digest == n.digest ? 0 : 2;
}

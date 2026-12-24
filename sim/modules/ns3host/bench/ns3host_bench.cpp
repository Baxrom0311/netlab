// Run time of the gate scenarios (point-to-point, 802.11ax, 5G-LENA NR): hosted on netlab's kernel, and native (DefaultSimulatorImpl)
// in a NativeWorld of the same binary. "run" is the simulation alone (the kernel's
// run_to_completion, or Simulator::Run), as the native drivers' run_s measures it; "all" adds
// building the model and destroying it. Digests are printed so that a timing is never of a run
// that differs. The figures in sim/docs/ns3host.md, "Cost", come from this, built optimised.
//
// usage: netlab_ns3host_bench [reps]
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>

#include "hosted_runs.hpp"

using namespace ns3host_test;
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

void report(const char* what, const Best& b, const Digests& d) {
    std::printf("%-28s run %.4f s  all %.4f s  events %llu digest %016llx model %016llx\n", what, b.run, b.all,
                static_cast<unsigned long long>(d.event_count), static_cast<unsigned long long>(d.event_digest),
                static_cast<unsigned long long>(d.model_digest));
}

template <class Hosted, class P>
Digests hosted(const P& p, Best& b) {
    const auto t0 = Clock::now();
    netlab::kernel::Simulation sim(netlab::kernel::Config{});
    Hosted h(sim, 0, p);
    const auto t1 = Clock::now();
    if (!sim.run_to_completion()) std::abort();
    const auto t2 = Clock::now();
    Digests d;
    if constexpr (requires { h.finish().d; }) d = h.finish().d;
    else d = h.finish();
    b.add(secs(t1, t2), secs(t0, Clock::now()));
    return d;
}

// `release` runs in the world after the simulation and before it is destroyed (the NR
// scenario's helpers are let go there, as its native driver does before Simulator::Destroy).
template <class Build, class Release = void (*)()>
Digests native(Build&& build, Best& b, Release release = [] {}) {
    const auto t0 = Clock::now();
    TraceRecorder ev, model;
    netlab::ns3host::NativeWorld w({netlab::ns3host::Uniform::ns3, event_hook(ev)});
    w.run_in([&] { build(model); });
    const auto t1 = Clock::now();
    w.run();
    const auto t2 = Clock::now();
    w.run_in(release);
    w.destroy();
    b.add(secs(t1, t2), secs(t0, Clock::now()));
    return digests(ev, w.event_count(), model);
}

}  // namespace

int main(int argc, char** argv) {
    const int reps = argc > 1 ? std::atoi(argv[1]) : 5;
    {
        const ns3host_scenario::P2pParams p;
        Best bh, bn;
        Digests h, n;
        for (int i = 0; i < reps; ++i) {
            h = hosted<HostedP2p>(p, bh);
            n = native([&](TraceRecorder& m) { ns3host_scenario::BuildP2p(p, m); }, bn);
        }
        report("p2p hosted", bh, h);
        report("p2p native (in-process)", bn, n);
    }
    for (double dist : {5.0, 40.0}) {
        ns3host_scenario::WifiHeParams p;
        p.distance_m = dist;
        Best bh, bn;
        Digests h, n;
        for (int i = 0; i < reps; ++i) {
            h = hosted<HostedWifi>(p, bh);
            ns3host_scenario::WifiHeResult res;
            ns3host_scenario::WifiHeCtx ctx{};
            n = native([&](TraceRecorder& m) { ns3host_scenario::BuildWifiHe(p, m, res, ctx); }, bn);
        }
        char a[64], b[64];
        std::snprintf(a, sizeof a, "wifi %.0f m hosted", dist);
        std::snprintf(b, sizeof b, "wifi %.0f m native (in-process)", dist);
        report(a, bh, h);
        report(b, bn, n);
    }
    for (double dist : {20.0, 600.0}) {
        ns3host_scenario::NrParams p;
        p.distance_m = dist;
        Best bh, bn;
        Digests h, n;
        for (int i = 0; i < reps; ++i) {
            h = hosted<HostedNr>(p, bh);
            ns3host_scenario::NrResult res;
            ns3host_scenario::NrCtx ctx{};
            n = native([&](TraceRecorder& m) { ns3host_scenario::BuildNr(p, m, res, ctx); }, bn,
                       [&] { ctx = {}; });
        }
        char a[64], b[64];
        std::snprintf(a, sizeof a, "nr %.0f m hosted", dist);
        std::snprintf(b, sizeof b, "nr %.0f m native (in-process)", dist);
        report(a, bh, h);
        report(b, bn, n);
    }
    return 0;
}

// Run time of the two gate scenarios: hosted on netlab's kernel, and native (DefaultSimulatorImpl)
// in a NativeWorld of the same binary. Prints the digests too, so a timing is never of a run that
// differs. The figures in sim/docs/ns3host.md, "Cost", come from this, built optimised.
//
// usage: netlab_ns3host_bench [reps]
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <vector>

#include "hosted_runs.hpp"

using namespace ns3host_test;

namespace {

template <class F>
double best_of(int reps, F&& f) {
    double best = 1e30;
    for (int i = 0; i < reps; ++i) {
        const auto t0 = std::chrono::steady_clock::now();
        f();
        best = std::min(best, std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count());
    }
    return best;
}

void report(const char* what, double s, const Digests& d) {
    std::printf("%-26s best %.4f s  events %llu digest %016llx model %016llx\n", what, s,
                static_cast<unsigned long long>(d.event_count), static_cast<unsigned long long>(d.event_digest),
                static_cast<unsigned long long>(d.model_digest));
}

}  // namespace

int main(int argc, char** argv) {
    const int reps = argc > 1 ? std::atoi(argv[1]) : 5;
    {
        ns3host_scenario::P2pParams p;
        Digests h, n;
        report("p2p hosted", best_of(reps, [&] { h = hosted_p2p(p); }), h);
        report("p2p native (in-process)", best_of(reps, [&] { n = native_p2p(p); }), n);
    }
    for (double d : {5.0, 40.0}) {
        ns3host_scenario::WifiHeParams p;
        p.distance_m = d;
        WifiRun h;
        Digests n;
        char a[64], b[64];
        std::snprintf(a, sizeof a, "wifi %.0f m hosted", d);
        std::snprintf(b, sizeof b, "wifi %.0f m native (in-proc)", d);
        report(a, best_of(reps, [&] { h = hosted_wifi(p); }), h.d);
        report(b, best_of(reps, [&] {
                   TraceRecorder ev, model;
                   ns3host_scenario::WifiHeResult res;
                   ns3host_scenario::WifiHeCtx ctx{};
                   netlab::ns3host::NativeWorld w({netlab::ns3host::Uniform::ns3, event_hook(ev)});
                   w.run_in([&] { ns3host_scenario::BuildWifiHe(p, model, res, ctx); });
                   w.run();
                   w.destroy();
                   n = digests(ev, w.event_count(), model);
               }), n);
    }
    return 0;
}

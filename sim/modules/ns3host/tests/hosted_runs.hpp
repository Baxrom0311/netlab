#pragma once
// Running the shared scenarios hosted (netlab's kernel) and natively in-process (NativeWorld),
// with the same trace records the native ns-3.46 drivers write (~/netlab-oracles/ns3/host-*/).
#include <cstdint>
#include <memory>
#include <vector>

#include "netlab/kernel/simulation.hpp"
#include "netlab/ns3host/world.hpp"
#include "nr_scenario.hpp"
#include "p2p_scenario.hpp"
#include "trace_recorder.hpp"
#include "wifi_he_scenario.hpp"

namespace ns3host_test {

using ns3host_scenario::TraceRecorder;

struct Digests {
    std::uint64_t events = 0, event_count = 0, event_digest = 0, model_lines = 0, model_digest = 0;
    bool operator==(const Digests&) const = default;
};

inline auto event_hook(TraceRecorder& r) {
    return [&r](const netlab::ns3host::EventRecord& e) {
        r.linef("%llu %u %u", static_cast<unsigned long long>(e.ts), e.context, e.uid);
    };
}

inline Digests digests(const TraceRecorder& ev, std::uint64_t count, const TraceRecorder& model) {
    return {ev.count(), count, ev.digest(), model.count(), model.digest()};
}

// One scenario instance hosted in `sim`'s partition `part`.
struct HostedP2p {
    ns3host_scenario::P2pParams params;  // the scenario keeps pointers into it
    TraceRecorder ev, model;
    std::unique_ptr<netlab::ns3host::World> w;
    HostedP2p(netlab::kernel::Simulation& sim, netlab::kernel::PartitionId part, ns3host_scenario::P2pParams p,
              netlab::ns3host::Uniform u = netlab::ns3host::Uniform::mrg32k3a)
        : params(p) {
        w = std::make_unique<netlab::ns3host::World>(sim, part, netlab::ns3host::WorldOptions{u, event_hook(ev)});
        w->run_in([&] { ns3host_scenario::BuildP2p(params, model); });
    }
    Digests finish() {
        w->destroy();
        return digests(ev, w->event_count(), model);
    }
};

inline Digests hosted_p2p(ns3host_scenario::P2pParams p, netlab::kernel::Config cfg = {},
                          netlab::ns3host::Uniform u = netlab::ns3host::Uniform::mrg32k3a) {
    netlab::kernel::Simulation sim(cfg);
    HostedP2p h(sim, 0, p, u);
    if (!sim.run_to_completion()) return {};
    return h.finish();
}

inline Digests native_p2p(ns3host_scenario::P2pParams p) {
    TraceRecorder ev, model;
    netlab::ns3host::NativeWorld w({netlab::ns3host::Uniform::ns3, event_hook(ev)});
    w.run_in([&] { ns3host_scenario::BuildP2p(p, model); });
    w.run();
    w.destroy();
    return digests(ev, w.event_count(), model);
}

struct WifiRun {
    Digests d;
    ns3host_scenario::WifiHeResult res;
};

struct HostedWifi {
    ns3host_scenario::WifiHeParams params;  // the scenario keeps pointers into it
    TraceRecorder ev, model;
    ns3host_scenario::WifiHeResult res;
    ns3host_scenario::WifiHeCtx ctx{};
    std::unique_ptr<netlab::ns3host::World> w;
    HostedWifi(netlab::kernel::Simulation& sim, netlab::kernel::PartitionId part, ns3host_scenario::WifiHeParams p,
               netlab::ns3host::Uniform u = netlab::ns3host::Uniform::mrg32k3a)
        : params(p) {
        w = std::make_unique<netlab::ns3host::World>(sim, part, netlab::ns3host::WorldOptions{u, event_hook(ev)});
        w->run_in([&] { ns3host_scenario::BuildWifiHe(params, model, res, ctx); });
    }
    WifiRun finish() {
        w->destroy();
        return {digests(ev, w->event_count(), model), res};
    }
};

inline WifiRun hosted_wifi(ns3host_scenario::WifiHeParams p, netlab::kernel::Config cfg = {},
                           netlab::ns3host::Uniform u = netlab::ns3host::Uniform::mrg32k3a) {
    netlab::kernel::Simulation sim(cfg);
    HostedWifi h(sim, 0, p, u);
    if (!sim.run_to_completion()) return {};
    return h.finish();
}

struct NrRun {
    Digests d;
    ns3host_scenario::NrResult res;
};

// The minimal 5G-LENA scenario (nr_scenario.hpp) hosted in `sim`'s partition `part`.
struct HostedNr {
    ns3host_scenario::NrParams params;  // the scenario keeps pointers into it
    TraceRecorder ev, model;
    ns3host_scenario::NrResult res;
    ns3host_scenario::NrCtx ctx{};
    std::unique_ptr<netlab::ns3host::World> w;
    HostedNr(netlab::kernel::Simulation& sim, netlab::kernel::PartitionId part, ns3host_scenario::NrParams p,
             netlab::ns3host::Uniform u = netlab::ns3host::Uniform::mrg32k3a)
        : params(p) {
        w = std::make_unique<netlab::ns3host::World>(sim, part, netlab::ns3host::WorldOptions{u, event_hook(ev)});
        w->run_in([&] { ns3host_scenario::BuildNr(params, model, res, ctx); });
    }
    NrRun finish() {
        // The helpers are released inside the world, before it is destroyed, as the native
        // driver releases them before Simulator::Destroy.
        w->run_in([&] { ctx = {}; });
        w->destroy();
        return {digests(ev, w->event_count(), model), res};
    }
};

inline NrRun hosted_nr(ns3host_scenario::NrParams p, netlab::kernel::Config cfg = {},
                       netlab::ns3host::Uniform u = netlab::ns3host::Uniform::mrg32k3a) {
    netlab::kernel::Simulation sim(cfg);
    HostedNr h(sim, 0, p, u);
    if (!sim.run_to_completion()) return {};
    return h.finish();
}

}  // namespace ns3host_test

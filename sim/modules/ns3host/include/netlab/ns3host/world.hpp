#pragma once
// netlab::ns3host::World - one ns-3.46 simulation hosted inside netlab's kernel.
//
// The world is one kernel module. Every event the ns-3 model schedules (Simulator::Schedule,
// ScheduleWithContext, ScheduleNow) becomes an event that module schedules for itself, so the
// kernel's clock, queue and partitioning run the model; ns-3's own scheduler is never used. What
// ns-3 keeps in globals (simulator, RNG seed/run/streams, NodeList, ChannelList, Names, Config,
// packet and PPDU uids, MAC allocators) is the world's own (sim/third_party/ns3/src/core/model/
// netlab-world.h), so worlds in different partitions run at once on different threads.
// See sim/docs/ns3host.md.
//
// This header names no ns-3 type, so a translation unit that includes it need not see ns-3.
#include <cstdint>
#include <functional>
#include <memory>
#include <utility>

#include "netlab/kernel/simulation.hpp"

namespace ns3::host {
struct World;
}

namespace netlab::ns3host {

// What RngStream draws its uniforms from in a hosted world (sim/docs/ns3host.md, "Random numbers").
enum class Uniform : std::uint8_t {
    mrg32k3a,  // netlab::rng::Mrg32k3a, seeded as ns-3 seeds RngStream: the numbers native draws
    ns3,       // ns-3.46's own RngStream code, unchanged
    xoshiro,   // netlab::rng::Rng(seed, stream, substream): netlab's generator, not ns-3's numbers
};

// One executed ns-3 event, as ns-3's PreEventHook sees it: timestamp in ns-3 time steps, context
// (node id, or 0xffffffff), uid.
struct EventRecord {
    std::int64_t ts = 0;
    std::uint32_t context = 0;
    std::uint32_t uid = 0;
};

struct WorldOptions {
    Uniform uniform = Uniform::mrg32k3a;
    // Called before each executed event, cancelled ones included (ns-3 counts and hooks those too).
    std::function<void(const EventRecord&)> on_event;
};

// Who runs a world's events when the world is not a kernel module of its own: a module that
// already is one (a process model, sim/modules/ns3dev) owns the world and runs its events as its
// own. The port must call World::fire(slot) at the time it was given, and must run the calls of
// one time in the order schedule() was called for them - which is what one module's own events of
// one time do under every kernel event order - so that ns-3's (timestamp, uid) order is kept.
class EventPort {
public:
    virtual ~EventPort() = default;
    // The kernel's present time, as the port's owner sees it.
    virtual SimTime now() const = 0;
    // Arrange for World::fire(slot) at `at` (never before now()). One pending call per slot.
    virtual void schedule(std::uint32_t slot, SimTime at) = 0;
    // Cancel the pending call for `slot`: true iff it was pending, and then it is never made.
    virtual bool cancel(std::uint32_t slot) = 0;
};

class World {
public:
    // Registers the world's module in `partition`. ns-3 time 0 is sim.now() at this call.
    World(kernel::Simulation& sim, kernel::PartitionId partition, WorldOptions options = {});
    // A world whose events `port` runs; no kernel module is registered. ns-3 time 0 is port.now().
    explicit World(EventPort& port, WorldOptions options = {});
    ~World();  // destroy(), if it has not run
    World(const World&) = delete;
    World& operator=(const World&) = delete;

    // Selects this world on the calling thread for the lifetime of the scope: the ns-3 calls made
    // meanwhile (building the model, reading its results) act on this world.
    class Scope {
    public:
        explicit Scope(World& w);
        ~Scope();
        Scope(const Scope&) = delete;
        Scope& operator=(const Scope&) = delete;

    private:
        ns3::host::World* previous_;
    };

    // Runs f() inside a Scope and returns what it returns.
    template <class F>
    decltype(auto) run_in(F&& f) {
        Scope s(*this);
        return std::forward<F>(f)();
    }

    // Simulator::Destroy() in this world: runs the ScheduleDestroy events and releases the model.
    void destroy();

    // ---- a world on an EventPort
    // Runs the event of `slot`; the port calls it. A slot that is no longer in flight (the world
    // was destroyed, or the event released) is ignored.
    void fire(std::uint32_t slot);
    // Runs f() as ns-3 code at the port's present time, in the context of ns-3 node `context`:
    // what an ns-3 event of that node at that time would be, except that it takes no uid and is
    // not counted (sim/docs/ns3dev.md, "Time"). The present time must lie on ns-3's step grid
    // (on_grid); the caller waits for the next step (next_step) if it does not.
    template <class F>
    decltype(auto) call(std::uint32_t context, F&& f) {
        Call c(*this, context);
        return std::forward<F>(f)();
    }
    bool on_grid(SimTime t) const;
    SimTime next_step(SimTime t) const;  // the first time >= t on the grid

    kernel::ModuleId module() const;
    // ns-3's Simulator::GetEventCount(): executed events, cancelled ones included.
    std::uint64_t event_count() const;
    // Simulator::Stop has run: the world's remaining events are dropped as they come due.
    bool stopped() const;
    // Picoseconds per ns-3 time step (1000 at ns-3's default resolution, NS).
    std::int64_t ps_per_step() const;

    struct Impl;  // defined in world.cpp

private:
    struct Call {
        Call(World& w, std::uint32_t context);
        ~Call();
        Call(const Call&) = delete;
        Call& operator=(const Call&) = delete;
        World& w_;
        ns3::host::World* previous_;
        std::uint32_t context_;
    };
    std::unique_ptr<Impl> impl_;
};

// ns-3 run as upstream runs it - DefaultSimulatorImpl, its own scheduler, Simulator::Run() on the
// calling thread - but in a world of its own, so that native and hosted runs of one model can be
// compared inside one process (the in-process oracle; sim/docs/ns3host.md, "Oracles").
class NativeWorld {
public:
    explicit NativeWorld(WorldOptions options = {.uniform = Uniform::ns3, .on_event = {}});
    ~NativeWorld();  // destroy(), if it has not run
    NativeWorld(const NativeWorld&) = delete;
    NativeWorld& operator=(const NativeWorld&) = delete;

    template <class F>
    decltype(auto) run_in(F&& f) {
        Selected s(*this);
        return std::forward<F>(f)();
    }
    void run();      // Simulator::Run()
    void destroy();  // Simulator::Destroy()
    std::uint64_t event_count() const;

private:
    struct Selected {
        explicit Selected(NativeWorld& w);
        ~Selected();
        ns3::host::World* previous_;
    };
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

}  // namespace netlab::ns3host

// netlab::ns3host::World: ns-3.46's SimulatorImpl over netlab's kernel. Our own implementation of
// ns-3's SimulatorImpl interface; the semantics it reproduces (uid numbering, what IsExpired
// answers, what GetEventCount counts, ScheduleDestroy) are DefaultSimulatorImpl's, read in
// sim/third_party/ns3 and listed in sim/docs/ns3host.md, "The seam".
#include "netlab/ns3host/world.hpp"

#include <cstdio>
#include <cstdlib>
#include <limits>
#include <list>
#include <mutex>
#include <vector>

#include "ns3/default-simulator-impl.h"
#include "ns3/event-id.h"
#include "ns3/event-impl.h"
#include "ns3/netlab-world.h"
#include "ns3/nstime.h"
#include "ns3/object-factory.h"
#include "ns3/simulator-impl.h"
#include "ns3/simulator.h"

#include "netlab/rng/generator.hpp"
#include "netlab/rng/mrg32k3a.hpp"

namespace netlab::ns3host {
namespace {

constexpr std::uint32_t kEvent = 1;  // a = slot, b = uid
constexpr std::uint32_t kFlush = 2;  // schedule what was scheduled outside a dispatch
constexpr kernel::Priority kEventPriority = 0;
constexpr kernel::Priority kFlushPriority = -1;  // before the world's own events of that time

[[noreturn]] void die(const char* what) {
    std::fprintf(stderr, "ns3host: %s\n", what);
    std::abort();
}

class MrgSource final : public ns3::host::UniformSource {
public:
    MrgSource(std::uint32_t seed, std::uint64_t stream, std::uint64_t substream) : g_(seed, stream, substream) {}
    double RandU01() override { return g_.uniform(); }
    std::unique_ptr<ns3::host::UniformSource> Clone() const override { return std::make_unique<MrgSource>(*this); }

private:
    rng::Mrg32k3a g_;
};

class XoshiroSource final : public ns3::host::UniformSource {
public:
    XoshiroSource(std::uint32_t seed, std::uint64_t stream, std::uint64_t substream) : r_(seed, stream, substream) {}
    double RandU01() override {
        double u = r_.uniform01();
        while (u == 0.0) u = r_.uniform01();  // RngStream's contract is the open interval
        return u;
    }
    std::unique_ptr<ns3::host::UniformSource> Clone() const override { return std::make_unique<XoshiroSource>(*this); }

private:
    rng::Rng r_;
};

std::unique_ptr<ns3::host::UniformSource> make_mrg(std::uint32_t seed, std::uint64_t stream, std::uint64_t substream, void*) {
    return std::make_unique<MrgSource>(seed, stream, substream);
}
std::unique_ptr<ns3::host::UniformSource> make_xoshiro(std::uint32_t seed, std::uint64_t stream, std::uint64_t substream, void*) {
    return std::make_unique<XoshiroSource>(seed, stream, substream);
}

class KernelSimulatorImpl;

}  // namespace

struct World::Impl {
    struct Slot {
        ns3::EventImpl* ev = nullptr;
        std::uint64_t ts = 0;
        std::uint32_t context = 0;
        std::uint32_t uid = 0;
        kernel::EventHandle handle{};
        bool removed = false;
    };

    Impl(kernel::Simulation* s, EventPort* p, WorldOptions o) : sim(s), port(p), opt(std::move(o)) {}

    kernel::Simulation* sim;  // a world that is a kernel module of its own
    EventPort* port;          // a world whose events a port runs
    WorldOptions opt;
    kernel::ModuleId module = 0;
    SimTime origin{};
    std::int64_t pps = 1000;
    ns3::host::World state;
    KernelSimulatorImpl* impl = nullptr;  // owned through state.simulator (one reference)
    bool destroyed = false;
    std::uint64_t final_count = 0;
    bool final_stopped = false;

    std::vector<Slot> slots;
    std::vector<std::uint32_t> free_slots;
    std::vector<std::uint32_t> pending;  // scheduled outside a dispatch, in uid order
    bool flush_posted = false;
    kernel::Context* ctx = nullptr;      // set while one of this world's events runs

    std::uint32_t take_slot() {
        if (!free_slots.empty()) {
            const std::uint32_t i = free_slots.back();
            free_slots.pop_back();
            return i;
        }
        slots.emplace_back();
        return static_cast<std::uint32_t>(slots.size() - 1);
    }
    void release(std::uint32_t i) {
        slots[i] = Slot{};
        free_slots.push_back(i);
    }

    // Kernel time of ns-3 time step `ts`; false if it lies beyond the kernel's range (never due).
    bool kernel_time(std::uint64_t ts, SimTime& out) const {
        const auto limit = static_cast<std::uint64_t>((SimTime::max().ps() - origin.ps()) / pps);
        if (ts >= limit) return false;
        out = SimTime::from_ps(origin.ps() + static_cast<std::int64_t>(ts) * pps);
        return true;
    }

    void enqueue_now(std::uint32_t i) {
        Slot& s = slots[i];
        SimTime at;
        if (!kernel_time(s.ts, at)) return;  // beyond the end of time: stays until teardown
        auto h = ctx->schedule_self(at - ctx->now(), kernel::Message{module, kEvent, i, s.uid, nullptr}, kEventPriority);
        if (!h) die("an ns-3 event could not be scheduled on the kernel");
        s.handle = *h;
    }

    void enqueue(std::uint32_t i) {
        if (port != nullptr) {
            SimTime at;
            if (!kernel_time(slots[i].ts, at)) return;  // beyond the end of time: stays until teardown
            port->schedule(i, at);
            return;
        }
        if (ctx != nullptr) {
            enqueue_now(i);
            return;
        }
        pending.push_back(i);
        if (!flush_posted) {
            auto h = sim->post(module, sim->now(), kernel::Message{module, kFlush, 0, 0, nullptr}, kFlushPriority);
            if (!h) die("an ns-3 event was scheduled outside the world's dispatch while the kernel runs");
            flush_posted = true;
        }
    }

    void handle(kernel::Context& c, const kernel::Message& m);
};

namespace {

class KernelSimulatorImpl final : public ns3::SimulatorImpl {
public:
    static ns3::TypeId GetTypeId() {
        static ns3::TypeId tid = ns3::TypeId("netlab::ns3host::KernelSimulatorImpl")
                                     .SetParent<ns3::SimulatorImpl>()
                                     .SetGroupName("Core");
        return tid;
    }

    explicit KernelSimulatorImpl(World::Impl* w) : w_(w) {}

    // ---- SimulatorImpl
    void Destroy() override {
        while (!destroy_events_.empty()) {
            ns3::Ptr<ns3::EventImpl> ev = destroy_events_.front().PeekEventImpl();
            destroy_events_.pop_front();
            if (!ev->IsCancelled()) ev->Invoke();
        }
    }
    bool IsFinished() const override { return unscheduled_ == 0 || stop_; }
    void Stop() override { stop_ = true; }
    ns3::EventId Stop(const ns3::Time& delay) override { return ns3::Simulator::Schedule(delay, &ns3::Simulator::Stop); }
    ns3::EventId Schedule(const ns3::Time& delay, ns3::EventImpl* event) override {
        return insert(event, delay, current_context_);
    }
    void ScheduleWithContext(std::uint32_t context, const ns3::Time& delay, ns3::EventImpl* event) override {
        insert(event, delay, context);
    }
    ns3::EventId ScheduleNow(ns3::EventImpl* event) override { return insert(event, ns3::Time(0), current_context_); }
    ns3::EventId ScheduleDestroy(ns3::EventImpl* event) override {
        ns3::EventId id(ns3::Ptr<ns3::EventImpl>(event, false), current_ts_, 0xffffffff, ns3::EventId::UID::DESTROY);
        destroy_events_.push_back(id);
        ++uid_;
        return id;
    }
    void Remove(const ns3::EventId& id) override {
        if (id.GetUid() == ns3::EventId::UID::DESTROY) {
            for (auto i = destroy_events_.begin(); i != destroy_events_.end(); ++i) {
                if (*i == id) {
                    destroy_events_.erase(i);
                    break;
                }
            }
            return;
        }
        if (IsExpired(id)) return;
        // Rare (ns-3 models cancel far more than they remove): find the slot by uid.
        for (std::uint32_t i = 0; i < w_->slots.size(); ++i) {
            World::Impl::Slot& s = w_->slots[i];
            if (s.ev == nullptr || s.removed || s.uid != id.GetUid()) continue;
            s.ev->Cancel();
            s.ev->Unref();
            s.removed = true;
            --unscheduled_;
            if (w_->port != nullptr) {
                if (w_->port->cancel(i)) w_->release(i);
            } else if (w_->ctx != nullptr && s.handle.valid() && w_->ctx->cancel(s.handle)) {
                w_->release(i);
            }
            return;
        }
    }
    void Cancel(const ns3::EventId& id) override {
        if (!IsExpired(id)) id.PeekEventImpl()->Cancel();
    }
    bool IsExpired(const ns3::EventId& id) const override {
        if (id.GetUid() == ns3::EventId::UID::DESTROY) {
            if (id.PeekEventImpl() == nullptr || id.PeekEventImpl()->IsCancelled()) return true;
            for (const auto& e : destroy_events_) {
                if (e == id) return false;
            }
            return true;
        }
        return id.PeekEventImpl() == nullptr || id.GetTs() < current_ts_ ||
               (id.GetTs() == current_ts_ && id.GetUid() <= current_uid_) || id.PeekEventImpl()->IsCancelled();
    }
    void Run() override { die("Simulator::Run() in a hosted world: netlab's kernel runs it (sim/docs/ns3host.md)"); }
    ns3::Time Now() const override { return ns3::TimeStep(current_ts_); }
    ns3::Time GetDelayLeft(const ns3::EventId& id) const override {
        if (IsExpired(id)) return ns3::TimeStep(0);
        return ns3::TimeStep(id.GetTs() - current_ts_);
    }
    ns3::Time GetMaximumSimulationTime() const override {
        return ns3::TimeStep(static_cast<std::uint64_t>((SimTime::max().ps() - w_->origin.ps()) / w_->pps - 1));
    }
    void SetScheduler(ns3::ObjectFactory) override {}  // the kernel's queue orders the events
    std::uint32_t GetSystemId() const override { return 0; }
    std::uint32_t GetContext() const override { return current_context_; }
    std::uint64_t GetEventCount() const override { return event_count_; }

    // ---- the world's side
    void fire(std::uint32_t slot) {
        World::Impl::Slot s = w_->slots[slot];
        w_->release(slot);
        if (s.removed) return;  // Remove() released its reference
        if (stop_) {            // after Simulator::Stop the rest is dropped as it comes due
            s.ev->Unref();
            return;
        }
        if (w_->opt.on_event) w_->opt.on_event(EventRecord{static_cast<std::int64_t>(s.ts), s.context, s.uid});
        --unscheduled_;
        ++event_count_;
        current_ts_ = s.ts;
        current_context_ = s.context;
        current_uid_ = s.uid;
        s.ev->Invoke();
        s.ev->Unref();
    }
    bool stopped() const { return stop_; }
    // World::call: ns-3 code run at step `ts` outside any event. Events of `ts` that have run keep
    // counting as expired; if none has, none does.
    std::uint32_t begin_call(std::uint64_t ts, std::uint32_t context) {
        if (ts != current_ts_) {
            current_ts_ = ts;
            current_uid_ = ns3::EventId::UID::INVALID;
        }
        const std::uint32_t previous = current_context_;
        current_context_ = context;
        return previous;
    }
    void end_call(std::uint32_t previous_context) { current_context_ = previous_context; }

protected:
    void DoDispose() override {
        for (std::uint32_t i = 0; i < w_->slots.size(); ++i) {
            World::Impl::Slot& s = w_->slots[i];
            if (s.ev != nullptr && !s.removed) s.ev->Unref();
            s = World::Impl::Slot{};
        }
        w_->pending.clear();
        ns3::SimulatorImpl::DoDispose();
    }

private:
    ns3::EventId insert(ns3::EventImpl* event, const ns3::Time& delay, std::uint32_t context) {
        if (delay.IsStrictlyNegative()) die("an ns-3 event was scheduled with a negative delay");
        const auto ts = static_cast<std::uint64_t>((delay + ns3::TimeStep(current_ts_)).GetTimeStep());
        const std::uint32_t uid = uid_++;
        ++unscheduled_;
        const std::uint32_t i = w_->take_slot();
        w_->slots[i] = World::Impl::Slot{event, ts, context, uid, {}, false};
        w_->enqueue(i);
        return ns3::EventId(event, ts, context, uid);
    }

    World::Impl* w_;
    bool stop_ = false;
    std::uint32_t uid_ = ns3::EventId::UID::VALID;
    std::uint32_t current_uid_ = ns3::EventId::UID::INVALID;
    std::uint64_t current_ts_ = 0;
    std::uint32_t current_context_ = ns3::Simulator::NO_CONTEXT;
    std::uint64_t unscheduled_ = 0;
    std::uint64_t event_count_ = 0;
    std::list<ns3::EventId> destroy_events_;
};

std::once_flag g_prepared;

// A new world starts where a fresh native process does after static initialisation: with the
// counters the process world reached during it, and with the uniform source asked for.
void start_world(ns3::host::World& w, Uniform uniform) {
    std::call_once(g_prepared, [] { ns3::host::PrepareProcess(); });
    ns3::host::World* none = ns3::host::SelectWorld(nullptr);
    const ns3::host::World& proc = ns3::host::CurrentWorld();
    ns3::host::SelectWorld(none);
    w.nextStreamIndex = proc.nextStreamIndex;
    w.packetUid = proc.packetUid;
    w.chunkUid = proc.chunkUid;
    w.mac8Index = proc.mac8Index;
    w.mac16Index = proc.mac16Index;
    w.mac48Index = proc.mac48Index;
    w.mac64Index = proc.mac64Index;
    w.spectrumModelUid = proc.spectrumModelUid;
    w.ppduUid = proc.ppduUid;
    w.phasedArrayIdCounter = proc.phasedArrayIdCounter;
    w.nrRaPreambleId = proc.nrRaPreambleId;
    switch (uniform) {
        case Uniform::mrg32k3a: w.uniformFactory = &make_mrg; break;
        case Uniform::xoshiro: w.uniformFactory = &make_xoshiro; break;
        case Uniform::ns3: w.uniformFactory = nullptr; break;
    }
}

// DefaultSimulatorImpl with the event hook the hosted world has.
class HookedDefaultSimulatorImpl final : public ns3::DefaultSimulatorImpl {
public:
    static ns3::TypeId GetTypeId() {
        static ns3::TypeId tid = ns3::TypeId("netlab::ns3host::HookedDefaultSimulatorImpl")
                                     .SetParent<ns3::DefaultSimulatorImpl>()
                                     .SetGroupName("Core");
        return tid;
    }
    explicit HookedDefaultSimulatorImpl(std::function<void(const EventRecord&)> f) : f_(std::move(f)) {}
    void PreEventHook(const ns3::EventId& id) override {
        f_(EventRecord{static_cast<std::int64_t>(id.GetTs()), id.GetContext(), id.GetUid()});
    }

private:
    std::function<void(const EventRecord&)> f_;
};

}  // namespace

void World::Impl::handle(kernel::Context& c, const kernel::Message& m) {
    ns3::host::World* previous = ns3::host::SelectWorld(&state);
    ns3::host::EnterDispatch();
    ctx = &c;
    if (m.kind == kEvent) {
        impl->fire(static_cast<std::uint32_t>(m.a));
    } else if (m.kind == kFlush) {
        flush_posted = false;
        std::vector<std::uint32_t> todo;
        todo.swap(pending);
        for (std::uint32_t i : todo) {
            if (slots[i].removed) {
                release(i);
                continue;
            }
            enqueue_now(i);
        }
    }
    ctx = nullptr;
    ns3::host::LeaveDispatch();
    ns3::host::SelectWorld(previous);
}

World::World(kernel::Simulation& sim, kernel::PartitionId partition, WorldOptions options)
    : impl_(std::make_unique<Impl>(&sim, nullptr, std::move(options))) {
    Impl& w = *impl_;
    start_world(w.state, w.opt.uniform);

    const ns3::Time one = ns3::TimeStep(1);
    const std::int64_t fs = one.GetFemtoSeconds();
    if (fs < 1000 || fs % 1000 != 0) die("ns-3's time resolution is finer than netlab's picosecond");
    w.pps = fs / 1000;
    w.origin = sim.now();

    auto id = sim.add_module(partition, [p = impl_.get()](kernel::Context& c, const kernel::Message& m) { p->handle(c, m); });
    if (!id) die("the world's kernel module could not be registered");
    w.module = *id;

    Scope s(*this);
    ns3::Ptr<KernelSimulatorImpl> impl = ns3::CreateObject<KernelSimulatorImpl>(impl_.get());
    w.impl = ns3::PeekPointer(impl);
    w.impl->Ref();  // the reference ns-3 keeps for the simulator slot (Simulator::Destroy drops it)
    w.state.simulator = w.impl;
}

World::World(EventPort& port, WorldOptions options) : impl_(std::make_unique<Impl>(nullptr, &port, std::move(options))) {
    Impl& w = *impl_;
    start_world(w.state, w.opt.uniform);
    const ns3::Time one = ns3::TimeStep(1);
    const std::int64_t fs = one.GetFemtoSeconds();
    if (fs < 1000 || fs % 1000 != 0) die("ns-3's time resolution is finer than netlab's picosecond");
    w.pps = fs / 1000;
    w.origin = port.now();
    Scope s(*this);
    ns3::Ptr<KernelSimulatorImpl> impl = ns3::CreateObject<KernelSimulatorImpl>(impl_.get());
    w.impl = ns3::PeekPointer(impl);
    w.impl->Ref();
    w.state.simulator = w.impl;
}

void World::fire(std::uint32_t slot) {
    Impl& w = *impl_;
    if (w.port == nullptr) die("World::fire on a world that is a kernel module of its own");
    if (w.destroyed || slot >= w.slots.size() || w.slots[slot].ev == nullptr) return;
    ns3::host::World* previous = ns3::host::SelectWorld(&w.state);
    ns3::host::EnterDispatch();
    w.impl->fire(slot);
    ns3::host::LeaveDispatch();
    ns3::host::SelectWorld(previous);
}

bool World::on_grid(SimTime t) const {
    const std::int64_t d = t.ps() - impl_->origin.ps();
    return d >= 0 && d % impl_->pps == 0;
}

SimTime World::next_step(SimTime t) const {
    const std::int64_t d = t.ps() - impl_->origin.ps();
    if (d <= 0) return impl_->origin;
    const std::int64_t steps = (d + impl_->pps - 1) / impl_->pps;
    return SimTime::from_ps(impl_->origin.ps() + steps * impl_->pps);
}

World::Call::Call(World& w, std::uint32_t context) : w_(w), previous_(nullptr), context_(0) {
    Impl& i = *w.impl_;
    if (i.port == nullptr) die("World::call on a world that is a kernel module of its own");
    if (i.destroyed) die("World::call on a destroyed world");
    const SimTime now = i.port->now();
    if (!w.on_grid(now)) die("World::call off ns-3's step grid (wait for World::next_step)");
    previous_ = ns3::host::SelectWorld(&i.state);
    ns3::host::EnterDispatch();
    context_ = i.impl->begin_call(static_cast<std::uint64_t>((now.ps() - i.origin.ps()) / i.pps), context);
}

World::Call::~Call() {
    w_.impl_->impl->end_call(context_);
    ns3::host::LeaveDispatch();
    ns3::host::SelectWorld(previous_);
}

World::~World() { destroy(); }

void World::destroy() {
    Impl& w = *impl_;
    if (w.destroyed) return;
    w.destroyed = true;
    Scope s(*this);
    w.final_count = w.impl->GetEventCount();
    w.final_stopped = w.impl->stopped();
    ns3::Simulator::Destroy();  // Destroy(), Unref(), slot = nullptr - as for native ns-3
    w.impl = nullptr;
}

World::Scope::Scope(World& w) : previous_(ns3::host::SelectWorld(&w.impl_->state)) {}
World::Scope::~Scope() { ns3::host::SelectWorld(previous_); }

kernel::ModuleId World::module() const { return impl_->module; }
std::uint64_t World::event_count() const { return impl_->impl ? impl_->impl->GetEventCount() : impl_->final_count; }
bool World::stopped() const { return impl_->impl ? impl_->impl->stopped() : impl_->final_stopped; }
std::int64_t World::ps_per_step() const { return impl_->pps; }

struct NativeWorld::Impl {
    WorldOptions opt;
    ns3::host::World state;
    bool destroyed = false;
    std::uint64_t final_count = 0;
};

NativeWorld::Selected::Selected(NativeWorld& w) : previous_(ns3::host::SelectWorld(&w.impl_->state)) {}
NativeWorld::Selected::~Selected() { ns3::host::SelectWorld(previous_); }

NativeWorld::NativeWorld(WorldOptions options) : impl_(std::make_unique<Impl>()) {
    impl_->opt = std::move(options);
    start_world(impl_->state, impl_->opt.uniform);
    if (impl_->opt.on_event) {
        Selected s(*this);
        ns3::Simulator::SetImplementation(ns3::CreateObject<HookedDefaultSimulatorImpl>(impl_->opt.on_event));
    }
}

NativeWorld::~NativeWorld() { destroy(); }

void NativeWorld::run() {
    Selected s(*this);
    ns3::Simulator::Run();
}

void NativeWorld::destroy() {
    if (impl_->destroyed) return;
    impl_->destroyed = true;
    Selected s(*this);
    impl_->final_count = ns3::Simulator::GetEventCount();
    ns3::Simulator::Destroy();
}

std::uint64_t NativeWorld::event_count() const {
    if (impl_->destroyed) return impl_->final_count;
    ns3::host::World* previous = ns3::host::SelectWorld(&impl_->state);
    const std::uint64_t n = ns3::Simulator::GetEventCount();
    ns3::host::SelectWorld(previous);
    return n;
}

}  // namespace netlab::ns3host

// The seam itself: every SimulatorImpl operation, hosted, against DefaultSimulatorImpl in a native
// world, on one small program that uses all of them (sim/docs/ns3host.md, "The seam").
#include <catch2/catch_test_macros.hpp>

#include <string>
#include <thread>
#include <vector>

#include "hosted_runs.hpp"
#include "kernel_port.hpp"
#include "ns3/event-id.h"
#include "ns3/nstime.h"
#include "ns3/packet.h"
#include "ns3/simulator.h"

using namespace ns3host_test;

namespace {

struct Probe {
    TraceRecorder* rec;
    std::vector<ns3::EventId> ids;

    void note(const char* what, int arg) {
        rec->linef("%s %d now %lld ctx %u", what, arg, static_cast<long long>(ns3::Simulator::Now().GetTimeStep()),
                   ns3::Simulator::GetContext());
    }
    void expiry(const char* tag) {
        std::string s = tag;
        for (const auto& id : ids) {
            s += ns3::Simulator::IsExpired(id) ? " x" : " p";
            s += std::to_string(ns3::Simulator::GetDelayLeft(id).GetTimeStep());
        }
        rec->line(s);
    }
    void fired(int i) {
        note("fired", i);
        if (i == 1) {
            // Same-time events in uid order, including ones scheduled now from inside an event.
            ns3::Simulator::ScheduleNow(&Probe::fired, this, 100);
            ns3::Simulator::Schedule(ns3::NanoSeconds(0), &Probe::fired, this, 101);
            ns3::Simulator::ScheduleWithContext(7, ns3::NanoSeconds(0), &Probe::fired, this, 102);
            ns3::Simulator::Cancel(ids[3]);  // pending: cancelled, still counted when due
            ns3::Simulator::Remove(ids[4]);  // pending: removed, never counted
            expiry("after-cancel");
        }
        if (i == 2) {
            ids.push_back(ns3::Simulator::Schedule(ns3::MicroSeconds(3), &Probe::fired, this, 20));
            ns3::Simulator::ScheduleWithContext(3, ns3::MicroSeconds(1), &Probe::fired, this, 21);
            ids.push_back(ns3::Simulator::Schedule(ns3::MicroSeconds(1), &Probe::fired, this, 22));
            ns3::Simulator::Remove(ids.back());  // removed in the same event that made it
            expiry("in-2");
        }
        if (i == 102) note("context-of-102", static_cast<int>(ns3::Simulator::GetContext()));
    }
    void destroyed(int i) { rec->linef("destroy %d", i); }
};

void build(Probe& pr) {
    pr.ids.push_back(ns3::Simulator::Schedule(ns3::MicroSeconds(1), &Probe::fired, &pr, 1));
    pr.ids.push_back(ns3::Simulator::Schedule(ns3::MicroSeconds(2), &Probe::fired, &pr, 2));
    pr.ids.push_back(ns3::Simulator::Schedule(ns3::MicroSeconds(1), &Probe::fired, &pr, 3));  // after 1
    pr.ids.push_back(ns3::Simulator::Schedule(ns3::MicroSeconds(5), &Probe::fired, &pr, 4));
    pr.ids.push_back(ns3::Simulator::Schedule(ns3::MicroSeconds(5), &Probe::fired, &pr, 5));
    pr.ids.push_back(ns3::Simulator::ScheduleNow(&Probe::fired, &pr, 0));
    pr.ids.push_back(ns3::Simulator::ScheduleDestroy(&Probe::destroyed, &pr, 1));
    ns3::EventId d2 = ns3::Simulator::ScheduleDestroy(&Probe::destroyed, &pr, 2);
    ns3::Simulator::Remove(d2);
    ns3::Simulator::ScheduleDestroy(&Probe::destroyed, &pr, 3);
    pr.ids.push_back(ns3::Simulator::Schedule(ns3::MicroSeconds(50), &Probe::fired, &pr, 9));  // after Stop
    ns3::Simulator::Stop(ns3::MicroSeconds(10));
    pr.ids.push_back(ns3::Simulator::Schedule(ns3::MicroSeconds(10), &Probe::fired, &pr, 8));  // after the stop event
    pr.expiry("setup");
}

}  // namespace

TEST_CASE("ns3host seam: every SimulatorImpl operation as DefaultSimulatorImpl does it", "[ns3host][seam]") {
    TraceRecorder nev(true), nrec(true), hev(true), hrec(true);
    Probe np{&nrec, {}}, hp{&hrec, {}};
    std::uint64_t ncount = 0, hcount = 0;
    {
        netlab::ns3host::NativeWorld w({netlab::ns3host::Uniform::ns3, event_hook(nev)});
        w.run_in([&] { build(np); });
        w.run();
        w.run_in([&] { np.expiry("end"); });
        w.destroy();
        ncount = w.event_count();
    }
    {
        netlab::kernel::Simulation sim(netlab::kernel::Config{});
        netlab::ns3host::World w(sim, 0, {netlab::ns3host::Uniform::mrg32k3a, event_hook(hev)});
        w.run_in([&] { build(hp); });
        REQUIRE(sim.run_to_completion());
        CHECK(w.stopped());
        w.run_in([&] { hp.expiry("end"); });
        w.destroy();
        hcount = w.event_count();
    }
    CHECK(hrec.lines() == nrec.lines());
    CHECK(hev.lines() == nev.lines());
    CHECK(hcount == ncount);
    CHECK(nrec.count() > 15);
}

TEST_CASE("ns3host seam: the world's events are its module's at ns-3's time", "[ns3host][seam]") {
    netlab::kernel::Config cfg;
    netlab::kernel::Simulation sim(cfg);
    // A world made when the kernel is already at 1 ms starts its own time at 0 there.
    REQUIRE(sim.run_until(netlab::SimTime::from_ms(1)));
    netlab::ns3host::World w(sim, 0);
    std::vector<long long> at;
    w.run_in([&] {
        ns3::Simulator::Schedule(ns3::MicroSeconds(7), [&] { at.push_back(ns3::Simulator::Now().GetTimeStep()); });
    });
    REQUIRE(sim.run_to_completion());
    REQUIRE(at.size() == 1);
    CHECK(at[0] == 7000);
    CHECK(sim.now() == netlab::SimTime::from_ms(1) + netlab::SimTime::from_us(7));
    CHECK(w.ps_per_step() == 1000);
    w.destroy();
}

TEST_CASE("ns3host seam: a world on an EventPort is DefaultSimulatorImpl too", "[ns3host][seam][port]") {
    TraceRecorder nev(true), nrec(true), hev(true), hrec(true);
    Probe np{&nrec, {}}, hp{&hrec, {}};
    std::uint64_t ncount = 0, hcount = 0;
    {
        netlab::ns3host::NativeWorld w({netlab::ns3host::Uniform::ns3, event_hook(nev)});
        w.run_in([&] { build(np); });
        w.run();
        w.run_in([&] { np.expiry("end"); });
        w.destroy();
        ncount = w.event_count();
    }
    {
        netlab::kernel::Simulation sim(netlab::kernel::Config{});
        KernelPort port(sim);
        netlab::ns3host::World w(port, {netlab::ns3host::Uniform::mrg32k3a, event_hook(hev)});
        port.attach(&w);
        CHECK(w.module() == 0);
        w.run_in([&] { build(hp); });
        REQUIRE(sim.run_to_completion());
        CHECK(w.stopped());
        w.run_in([&] { hp.expiry("end"); });
        w.destroy();
        hcount = w.event_count();
    }
    CHECK(hrec.lines() == nrec.lines());
    CHECK(hev.lines() == nev.lines());
    CHECK(hcount == ncount);
}

TEST_CASE("ns3host seam: World::call runs ns-3 code at the port's time, on the grid only", "[ns3host][seam][port]") {
    netlab::kernel::Simulation sim(netlab::kernel::Config{});
    KernelPort port(sim);
    netlab::ns3host::World w(port);
    port.attach(&w);
    CHECK(w.on_grid(netlab::SimTime::from_ps(5000)));
    CHECK_FALSE(w.on_grid(netlab::SimTime::from_ps(5001)));
    CHECK(w.next_step(netlab::SimTime::from_ps(5001)) == netlab::SimTime::from_ps(6000));
    CHECK(w.next_step(netlab::SimTime::from_ps(6000)) == netlab::SimTime::from_ps(6000));
    std::vector<std::string> seen;
    ns3::EventId later;
    // An event at 2 us; a call at 2 us (made from the port's own module before that event runs)
    // must see it pending, and what it schedules at delay 0 runs at 2 us, after it.
    w.run_in([&] {
        later = ns3::Simulator::Schedule(ns3::MicroSeconds(2), [&] { seen.push_back("event"); });
    });
    REQUIRE(sim.run_until(netlab::SimTime::from_us(1)));
    // Outside any dispatch the port's present time is the kernel's: 1 us is on the grid.
    w.call(9, [&] {
        CHECK(ns3::Simulator::Now() == ns3::MicroSeconds(1));
        CHECK(ns3::Simulator::GetContext() == 9u);
        CHECK_FALSE(ns3::Simulator::IsExpired(later));
        ns3::Simulator::Schedule(ns3::MicroSeconds(1), [&] {
            seen.push_back("scheduled-by-call ctx " + std::to_string(ns3::Simulator::GetContext()));
        });
    });
    REQUIRE(sim.run_to_completion());
    REQUIRE(seen.size() == 2);
    CHECK(seen[0] == "event");
    CHECK(seen[1] == "scheduled-by-call ctx 9");
    w.destroy();
}

// Finding T22: a world runs on whichever thread runs its partition, so a packet made on one
// thread can be freed on another - one that has never made a packet, whose buffer free list is
// still unmade. Upstream (one thread) read through that list; this frees the buffer directly.
TEST_CASE("ns3host: a packet made on one thread is freed on a thread that never made one (finding T22)",
          "[ns3host][seam]") {
    netlab::ns3host::NativeWorld w;
    ns3::Ptr<ns3::Packet> p;
    w.run_in([&] { p = ns3::Create<ns3::Packet>(1500); });
    std::uint32_t size = 0;
    std::thread fresh([&] {
        w.run_in([&] {
            size = p->GetSize();
            p = nullptr;  // the last reference: the buffer is recycled on this thread
        });
    });
    fresh.join();
    CHECK(size == 1500);
    CHECK(p == nullptr);
    w.destroy();
}

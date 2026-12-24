// The three rules that order events of one time and priority (scheduler.hpp, finding K72).
//
// PROVENANCE: ours. The shapes are miniatures of the ones measured on the reference with
// ~/netlab-oracles/opnet/ema/src/NLTRmk.em.c mode 5; sim/modules/process/tests/test_instant_order.cpp
// runs the measured script itself. Here the point is the kernel's own contract: what each rule
// does with one queue, and that under each rule the result is the same for every partitioning and
// thread count -- which for Lineage means that ranks handed out at barriers reproduce the order a
// single queue gets from a counter.
#include <catch2/catch_test_macros.hpp>
#include <string>
#include <vector>

#include "netlab/kernel/scheduler.hpp"
#include "workload.hpp"

using namespace netlab;
using namespace netlab::kernel;
using namespace netlab::kernel::testing;

namespace {
SimTime us(std::int64_t v) { return SimTime::from_us(v); }

// Source 9 has an event pending for t = 5 that was scheduled first; source 1's was scheduled
// second. Each, when it runs, schedules another for the same instant. (Shape E5.)
std::string rounds(EventOrder o) {
    Scheduler s;
    s.set_order(o);
    std::string ran;
    (void)s.schedule(us(1), 0, 9, [&] {
        (void)s.schedule(us(5), 0, 9, [&] {
            ran += "F ";
            (void)s.schedule(us(5), 0, 9, [&] { ran += "F' "; });
        });
    });
    (void)s.schedule(us(2), 0, 1, [&] {
        (void)s.schedule(us(5), 0, 1, [&] {
            ran += "A ";
            (void)s.schedule(us(5), 0, 1, [&] { ran += "A' "; });
        });
    });
    s.run_until(us(10));
    return ran;
}
}  // namespace

TEST_CASE("K72 one queue: what each order does with two rounds of one instant", "[order]") {
    CHECK(rounds(EventOrder::Source) == "A A' F F' ");   // the lower source runs its whole chain first
    CHECK(rounds(EventOrder::Bounded) == "F A A' F' ");  // the rounds, but one round by source
    CHECK(rounds(EventOrder::Lineage) == "F A F' A' ");  // the reference's (measured, shape E5)
}

TEST_CASE("K72 one queue: Lineage is insertion order, and priority still comes first", "[order]") {
    Scheduler s;
    s.set_order(EventOrder::Lineage);
    std::string ran;
    // From outside, in this order, all for t = 3: source ids descending, one of them prioritised.
    (void)s.schedule(us(3), 0, 7, [&] { ran += "a"; });
    (void)s.schedule(us(3), 0, 5, [&] { ran += "b"; });
    (void)s.schedule(us(3), -1, 6, [&] { ran += "P"; });  // lower number runs first
    (void)s.schedule(us(3), 0, 2, [&] {
        ran += "c";
        // scheduled for now: behind what is pending at its priority, ahead of nothing earlier
        (void)s.schedule(us(3), 0, 1, [&] { ran += "e"; });
        (void)s.schedule(us(3), -1, 1, [&] { ran += "Q"; });  // jumps the pending ones
    });
    (void)s.schedule(us(3), 0, 9, [&] { ran += "d"; });
    s.run_until(us(3));
    CHECK(ran == "PabcQde");
}

TEST_CASE("K72 one queue: a cancelled event's place is gone; scheduling again takes a new one", "[order]") {
    Scheduler s;
    s.set_order(EventOrder::Lineage);
    std::string ran;
    auto h = s.schedule(us(9), 0, 1, [&] { ran += "old"; });
    (void)s.schedule(us(9), 0, 2, [&] { ran += "C"; });
    REQUIRE(h);
    CHECK(s.cancel(*h));
    (void)s.schedule(us(9), 0, 1, [&] { ran += "A"; });
    (void)s.schedule(us(9), 0, 3, [&] { ran += "E"; });
    s.run_until(us(9));
    CHECK(ran == "CAE");  // measured, shape E10
}

// The ring workload collides many events on one timestamp, with three priorities, self sends,
// decoy timers cancelled or not, and (cancel_tokens) remote cancellations. Every module folds
// what it handles, in the order it handles it, into a hash, and draws its next move from a
// generator it advances per event: one event out of place changes everything after it.
TEST_CASE("K72 every order gives one result for every partitioning and thread count", "[order][determinism]") {
    std::vector<std::uint64_t> results;
    for (EventOrder o : {EventOrder::Source, EventOrder::Bounded, EventOrder::Lineage}) {
        for (bool hetero : {false, true}) {
            RingConfig cfg;
            cfg.order = o;
            cfg.colliding_posts = true;
            cfg.zero_delay = true;
            cfg.modules = 60;
            cfg.end = SimTime::from_ms(3);
            cfg.hetero_lookahead = hetero;
            cfg.trace = true;
            cfg.partitions = 1;
            const RingResult ref = run_ring(cfg);
            REQUIRE(ref.errors == 0);
            REQUIRE(ref.events > 10000);
            for (std::uint32_t p : {2u, 3u, 5u, 12u}) {
                for (std::uint32_t t : {1u, 2u, 4u, 8u}) {
                    cfg.partitions = p;
                    cfg.threads = t;
                    const RingResult r = run_ring(cfg);
                    INFO("order " << static_cast<int>(o) << " hetero " << hetero << " partitions " << p << " threads " << t);
                    CHECK(r.errors == 0);
                    CHECK(r.events == ref.events);
                    CHECK(r.hash == ref.hash);
                    CHECK(r.trace_hash == ref.trace_hash);
                }
            }
            results.push_back(ref.hash);
        }
    }
    // The workload does tell the three apart: the same case under another order is another run.
    CHECK(results[0] != results[2]);
    CHECK(results[0] != results[4]);
    CHECK(results[2] != results[4]);
}

TEST_CASE("K72 Lineage: a window cut short leaves events waiting for a rank, and the result is the same",
          "[order][determinism]") {
    RingConfig cfg;
    cfg.order = EventOrder::Lineage;
    cfg.modules = 60;
    cfg.end = SimTime::from_ms(3);
    cfg.hetero_lookahead = true;  // partitions run ahead of each other by different amounts
    cfg.colliding_posts = true;
    cfg.zero_delay = true;
    cfg.partitions = 1;
    const RingResult ref = run_ring(cfg);
    REQUIRE(ref.errors == 0);
    std::uint64_t held = 0;
    for (std::uint64_t budget : {std::uint64_t{0}, std::uint64_t{1}, std::uint64_t{7}, std::uint64_t{64}}) {
        for (std::uint32_t p : {2u, 5u, 12u}) {
            cfg.partitions = p;
            cfg.threads = 4;
            cfg.max_events_per_window = budget;
            const RingResult r = run_ring(cfg);
            INFO("budget " << budget << " partitions " << p);
            CHECK(r.errors == 0);
            CHECK(r.events == ref.events);
            CHECK(r.hash == ref.hash);
            held += r.held;
        }
    }
    CHECK(held > 0);  // the path this case is here for did run
}

TEST_CASE("K72 Lineage: remote cancellation of an event that is still waiting for its rank", "[order][determinism]") {
    RingConfig cfg;
    cfg.order = EventOrder::Lineage;
    cfg.modules = 48;
    cfg.end = SimTime::from_ms(3);
    cfg.cancel_tokens = true;
    cfg.strict_link_cancel = true;  // the cancellation rule that makes cancel_tokens partition-invariant
    cfg.hetero_lookahead = true;
    cfg.partitions = 1;
    const RingResult ref = run_ring(cfg);
    REQUIRE(ref.errors == 0);
    REQUIRE(ref.cancels > 0);
    for (std::uint32_t p : {2u, 4u, 6u}) {
        for (std::uint64_t budget : {std::uint64_t{3}, std::uint64_t{8192}}) {
            cfg.partitions = p;
            cfg.threads = 4;
            cfg.max_events_per_window = budget;
            const RingResult r = run_ring(cfg);
            INFO("partitions " << p << " budget " << budget);
            CHECK(r.errors == 0);
            CHECK(r.cancel_failures == 0);
            CHECK(r.events == ref.events);
            CHECK(r.cancels == ref.cancels);
            CHECK(r.hash == ref.hash);
        }
    }
}

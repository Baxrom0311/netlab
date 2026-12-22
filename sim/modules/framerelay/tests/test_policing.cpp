// Rate enforcement driven from a live network, above CIR, over several measurement intervals,
// with the marked / tagged / dropped counts asserted exactly against the arithmetic.
#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <numeric>

#include "frnet.hpp"

using namespace netlab::framerelay;
using namespace netlab::framerelay::testing;
using Catch::Approx;

namespace {

// One access node and one switch, so that frames which get through are observable at the far
// end and those which do not are observable in the counters.
struct Rig {
    Net net;
    ObjId a = kInvalidObjId, b = kInvalidObjId, s = kInvalidObjId;

    Rig(const AccessPvc& a_pvc, std::vector<SendSpec> sends, std::int32_t b_dlci = 100,
        double line_rate = kRateT1) {
        AccessConfig ca;
        ca.pvcs = {a_pvc};
        ca.default_rate_bps = line_rate;
        AccessConfig cb;
        cb.pvcs = {pvc(b_dlci, 0, 0, 0, 0)};
        cb.default_rate_bps = line_rate;
        SwitchConfig cs;
        cs.port_count = 2;
        cs.default_rate_bps = line_rate;
        cs.table = {{0, a_pvc.dlci, 1, b_dlci}, {1, b_dlci, 0, a_pvc.dlci}};
        a = net.add_access("a", ca, 1, std::move(sends)).fr;
        b = net.add_access("b", cb, 1).fr;
        s = net.add_switch("s", cs);
        REQUIRE(net.link(a, 0, s, 0, SimTime{}));
        REQUIRE(net.link(s, 1, b, 0, SimTime{}));
    }
    const FrAccess* acc() const { return net.access_process("a"); }
    const AppHooks& far() const { return *net.access("b").hooks; }
};

}  // namespace

TEST_CASE("a source above CIR is tagged and then dropped, exactly where the arithmetic says",
          "[framerelay][policing]") {
    // CIR = 64 kbit/s, Bc = 6400 bits, Be = 3200 bits.
    //   T = Bc / CIR = 0.1 s.
    //   A frame is 928 payload bits + 72 overhead = 1000 bits, so an interval holds
    //   Bc = 6400 -> 6 frames conforming (6000 <= 6400) and the 7th lands at 7000 > 6400,
    //   Bc + Be = 9600 -> the 7th, 8th and 9th are tagged (7000, 8000, 9000 all <= 9600) and
    //   the 10th at 10000 > 9600 is dropped, as is every later frame of that interval.
    //
    // The source sends one frame every 5 ms = 200 frames/s = 200 kbit/s, i.e. 3.125x CIR, for
    // 0.5 s: five whole measurement intervals of 20 frames each.
    const AccessPvc p = pvc(16, 64'000, 6400, 3200, 0, "policed");
    Rig r(p, {SendSpec{1.0, 100, 0.005, 928, 0}});
    // This case is about the Tc TIMER, so it asks for one: the reference's default, timer
    // management efficiency, runs none on a policing PVC (finding F13, tests/test_sim_efficiency.cpp).
    set_sim_efficiency(r.net.network(), SimEfficiency::None);
    REQUIRE(r.net.run(sec(2.0)));

    const FrAccess* acc = r.acc();
    REQUIRE(acc != nullptr);
    const PolicerCounters& pc = acc->policer_counters(0);
    CHECK(pc.frames_offered == 100);
    // Five intervals, 20 frames offered in each: 6 conforming, 3 tagged, 11 dropped.
    CHECK(pc.frames_conforming == 5 * 6);
    CHECK(pc.frames_tagged == 5 * 3);
    CHECK(pc.frames_discarded == 5 * 11);
    CHECK(pc.frames_conforming + pc.frames_tagged + pc.frames_discarded == 100);
    // The bits agree too: every frame is 1000 bits.
    CHECK(pc.bits_offered == 100'000);
    CHECK(pc.bits_forwarded == 45 * 1000);
    CHECK(pc.bits_discarded == 55 * 1000);
    // The forwarded bits per interval are exactly Bc + Be - 600, because the 10th frame would
    // have crossed Bc + Be and its bits stay in the counter: 9 * 1000 = 9000 = 9600 - 600.
    CHECK(pc.bits_forwarded / 5 == 9000);

    const AccessPvcCounters& c = acc->counters(0);
    CHECK(c.frames_offered == 100);
    CHECK(c.frames_sent == 45);
    CHECK(c.frames_tagged == 15);
    CHECK(c.frames_discarded == 55);

    // What arrived at the far end: 45 frames, 15 of them DE.
    const AppHooks& far = r.far();
    CHECK(far.rx.size() == 45);
    const auto de_count = static_cast<std::size_t>(
        std::count_if(far.rx.begin(), far.rx.end(), [](const Rx& x) { return x.de; }));
    CHECK(de_count == 15);
    // No congestion anywhere on this run, so no FECN and no BECN.
    CHECK(std::none_of(far.rx.begin(), far.rx.end(), [](const Rx& x) { return x.fecn || x.becn; }));

    // The network-wide Residual Error Rate is destroyed over SENT, not over offered: 55/45, not
    // 55/100. The reference divides by the frames that were sent and keeps a destroyed frame out
    // of the denominator, so the series is deliberately unbounded above 1 -- it is a lower bound
    // on loss and not a fraction of the offered traffic (frms_support_v2.ex.c:180-189). Finding
    // F3. The switch drops nothing on this run - asserted just above - so every sample in the
    // global series is this FRAD's, one per discard (FR-D8).
    const auto rer = r.net.network().global_stat(stat_name::kResidualErrorRate);
    REQUIRE(rer.size() == 55);
    CHECK(rer.back().value == Approx(55.0 / 45.0));
    CHECK(rer.back().value > 1.0);
}

TEST_CASE("the first interval of a run has the full allowance", "[framerelay][policing]") {
    // Nine frames at the very start of the first interval all get through (6 conforming, 3
    // tagged) and the tenth does not: the counter starts at zero, i.e. the buckets start full.
    const AccessPvc p = pvc(16, 64'000, 6400, 3200);
    Rig r(p, {SendSpec{0.0, 12, 0.001, 928, 0}});
    REQUIRE(r.net.run(sec(0.5)));
    const PolicerCounters& pc = r.acc()->policer_counters(0);
    CHECK(pc.frames_conforming == 6);
    CHECK(pc.frames_tagged == 3);
    CHECK(pc.frames_discarded == 3);
}

TEST_CASE("the measurement interval is a hard boundary, not a sliding window",
          "[framerelay][policing]") {
    // Bc = 6400, Be = 0, T = 0.1 s. Seven frames of 1000 bits at 0.099 s and seven at 0.101 s.
    // A sliding window of 0.1 s would drop most of the second burst; a hard boundary does not.
    //
    // **Rewritten on 2026-12-20 for finding F4, and again on 2026-12-22 for F14.** The reference
    // charges a frame when the line is given to it, not when it arrives, and the line is a T1, so
    // the fourteen frames are tested 647.7 us apart and fall where that puts them: two in the
    // interval ending at 0.1 and six in the next. The seventh of those is the one dropped, and the
    // reference's handler ends there with the port free -- so the five frames behind it stay
    // queued, uncharged, until something calls the handler again. Nothing in a policing
    // connection does that but a frame from above or a transmission completing: its measurement
    // timer, where it has one, only resets the counter (frms_frad_conn_v2.pr.c:2614-2629). The
    // 2026-12-20 version of this case had the timer at 0.2 move the five on; here a fifteenth
    // frame at 0.25 does, and it and the five are the six that fit the interval it arrives in.
    // The hard boundary is still what the case is about.
    const AccessPvc p = pvc(16, 64'000, 6400, 0);
    for (const SimEfficiency mode : {SimEfficiency::TimerManagement, SimEfficiency::None}) {
        INFO(to_string(mode));
        Rig stalled(p, {SendSpec{0.099, 7, 0, 928, 0}, SendSpec{0.101, 7, 0, 928, 0}});
        set_sim_efficiency(stalled.net.network(), mode);
        REQUIRE(stalled.net.run(sec(1.0)));
        const PolicerCounters& sc = stalled.acc()->policer_counters(0);
        CHECK(sc.frames_offered == 9);  // what was TESTED: five are still queued at the end
        CHECK(sc.frames_conforming == 8);
        CHECK(sc.frames_discarded == 1);
        CHECK(stalled.far().rx.size() == 8);

        Rig r(p, {SendSpec{0.099, 7, 0, 928, 0}, SendSpec{0.101, 7, 0, 928, 0}, SendSpec{0.25, 1, 0, 928, 0}});
        set_sim_efficiency(r.net.network(), mode);
        REQUIRE(r.net.run(sec(1.0)));
        const PolicerCounters& pc = r.acc()->policer_counters(0);
        CHECK(pc.frames_offered == 15);
        CHECK(pc.frames_conforming == 14);
        CHECK(pc.frames_tagged == 0);
        CHECK(pc.frames_discarded == 1);
        REQUIRE(r.far().rx.size() == 14);
        CHECK(r.far().rx[8].time > sec(0.25));  // nothing between the drop and the frame at 0.25
    }
}

TEST_CASE("a dropped frame's bits are not refunded inside the interval", "[framerelay][policing]") {
    // Bc = 2000, Be = 0, T = 1 s. One 1600-bit frame fits; a second 1600-bit frame does not and
    // is dropped - and then even a 72-bit empty frame is dropped, because the counter is at
    // 3200. A token bucket would have let the small one through.
    const AccessPvc p = pvc(16, 2000, 2000, 0);
    Rig r(p, {SendSpec{0.0, 1, 0, 1528, 0}, SendSpec{0.1, 1, 0, 1528, 0}, SendSpec{0.2, 1, 0, 0, 0}});
    REQUIRE(r.net.run(sec(0.5)));
    const PolicerCounters& pc = r.acc()->policer_counters(0);
    CHECK(pc.frames_offered == 3);
    CHECK(pc.frames_conforming == 1);
    CHECK(pc.frames_discarded == 2);
    CHECK(r.acc()->policer(0)->bit_usage_counter() == 1600 + 1600 + 72);
}

TEST_CASE("a zero-CIR PVC tags every frame and drops none", "[framerelay][policing]") {
    const AccessPvc p = pvc(16, 0, 0, 0);
    Rig r(p, {SendSpec{0.0, 50, 0.001, 928, 0}});
    REQUIRE(r.net.run(sec(1.0)));
    const PolicerCounters& pc = r.acc()->policer_counters(0);
    CHECK(pc.frames_offered == 50);
    CHECK(pc.frames_tagged == 50);
    CHECK(pc.frames_conforming == 0);
    CHECK(pc.frames_discarded == 0);
    const AppHooks& far = r.far();
    CHECK(far.rx.size() == 50);
    CHECK(std::all_of(far.rx.begin(), far.rx.end(), [](const Rx& x) { return x.de; }));
}

TEST_CASE("the Bit Usage Counter statistic is the value each interval reached",
          "[framerelay][policing]") {
    // Same parameters as the first case: every interval reaches 20 * 1000 = 20000 bits, because
    // a dropped frame still counts. Five intervals of traffic, and the timer writes one sample
    // at the end of each interval it runs in.
    const AccessPvc p = pvc(16, 64'000, 6400, 3200);
    Rig r(p, {SendSpec{0.0, 100, 0.005, 928, 0}});
    // This case is about the Tc TIMER, so it asks for one: the reference's default, timer
    // management efficiency, runs none on a policing PVC (finding F13, tests/test_sim_efficiency.cpp).
    set_sim_efficiency(r.net.network(), SimEfficiency::None);
    // 0.65 s and not 0.6: the interval timer due at exactly the duration never runs (the
    // reference never executes an event there, finding K60), and the sample this case ends on
    // is the one written at 0.6. Until 2026-12-22 the run was 0.6 s long and relied on it.
    REQUIRE(r.net.run(sec(0.65)));
    const auto samples = r.net.stat(r.a, stat_name::kPvcBitUsageCounter, 0);
    REQUIRE(samples.size() >= 5);
    for (std::size_t k = 0; k < 5; ++k) {
        CHECK(samples[k].time == sec(0.1 * static_cast<double>(k + 1)));
        CHECK(samples[k].value == 20'000.0);
    }
    // After the traffic stops the counter reaches zero and stays there.
    CHECK(samples.back().value == 0.0);
}

TEST_CASE("Load counts what was offered to the network, not what got through",
          "[framerelay][policing]") {
    const AccessPvc p = pvc(16, 64'000, 6400, 3200);
    Rig r(p, {SendSpec{0.0, 20, 0.005, 928, 0}});
    REQUIRE(r.net.run(sec(0.5)));
    // 9 of the 20 frames were handed to the network; Load has one sample per handed frame.
    const auto load_pkts = r.net.stat(r.a, stat_name::kPvcLoadPackets, 0);
    CHECK(load_pkts.size() == 9);
    const auto load_bits = r.net.stat(r.a, stat_name::kPvcLoadBits, 0);
    CHECK(load_bits.size() == 9);
    const double total = std::accumulate(load_bits.begin(), load_bits.end(), 0.0,
                                         [](double s, const Sample& x) { return s + x.value; });
    CHECK(total == 9000.0);
    // The local rate form is a square wave as wide as the frame's own transmission time: the
    // value when the frame is handed to the line and a zero when the last bit leaves it. That
    // is the shape the reference writes, and the shape a "/sec" capture integrates correctly.
    const SimTime tx = SimTime::from_seconds(1000.0 / kRateT1);
    const auto load_bits_sec = r.net.stat(r.a, stat_name::kPvcLoadBitsSec, 0);
    REQUIRE(load_bits_sec.size() == 18);
    for (std::size_t k = 0; k + 1 < load_bits_sec.size(); k += 2) {
        CHECK(load_bits_sec[k].value == 1000.0);
        CHECK(load_bits_sec[k + 1].value == 0.0);
        CHECK(load_bits_sec[k + 1].time == load_bits_sec[k].time + tx);
    }
    // Outbound Utilization carries the same wave as a percentage of the rate the PVC is
    // measured against - here its CIR of 64 kbit/s, so a 1000-bit frame is 1.5625%.
    const auto out_util = r.net.stat(r.a, stat_name::kPvcOutboundUtilization, 0);
    REQUIRE(out_util.size() == 18);
    for (std::size_t k = 0; k + 1 < out_util.size(); k += 2) {
        CHECK(out_util[k].value == 100.0 * 1000.0 / 64'000.0);
        CHECK(out_util[k + 1].value == 0.0);
        CHECK(out_util[k + 1].time == out_util[k].time + tx);
    }
    // Throughput is the other direction and saw nothing on this run.
    CHECK(r.net.stat(r.a, stat_name::kPvcThroughputPackets, 0).empty());
    // And the far end's Throughput saw all nine.
    CHECK(r.net.stat(r.b, stat_name::kPvcThroughputPackets, 0).size() == 9);
}

TEST_CASE("traffic shaping delays frames instead of dropping them", "[framerelay][policing]") {
    // The same offered load as the first case, but shaping: the credit starts at zero and grows
    // by `Byte Increment` every interval, so nothing is dropped - frames wait.
    //
    // CIR = 64 kbit/s, Bc = 6400, Be = 3200, T = 0.1 s. On auto, the byte increment is
    // max(Bc/8, 125) = 800 bytes and the limit is 800 + Be/8 = 1200 bytes. A frame is 125
    // bytes, so each interval releases 800/125 = 6.4 -> 6 frames (and the remainder carries
    // over), with at most 1200 bytes of credit held.
    AccessPvc p = pvc(16, 64'000, 6400, 3200, 0, "shaped");
    p.traffic_shaping = true;
    p.shaping_queue_frames = 0;  // unbounded
    Rig r(p, {SendSpec{0.0, 30, 0.005, 928, 0}});
    REQUIRE(r.net.run(sec(5.0)));

    const FrAccess* acc = r.acc();
    const AccessPvcCounters& c = acc->counters(0);
    CHECK(c.frames_offered == 30);
    CHECK(c.frames_discarded == 0);   // shaping never polices
    CHECK(c.frames_queue_full == 0);  // the queue was unbounded
    CHECK(c.frames_sent == 30);       // every frame eventually left
    // The last frame left well after the last one arrived: 30 frames of 125 bytes = 3750 bytes
    // need 3750/800 = 4.6875 intervals of credit, so the queue drains around t = 0.5 s while
    // the offered burst ended at 0.145 s.
    const AppHooks& far = r.far();
    REQUIRE(far.rx.size() == 30);
    CHECK(far.rx.back().time > sec(0.4));
    CHECK(far.rx.back().time < sec(0.7));
}

TEST_CASE("a bounded shaping queue drops at the tail", "[framerelay][policing]") {
    AccessPvc p = pvc(16, 64'000, 6400, 3200);
    p.traffic_shaping = true;
    p.shaping_queue_frames = 4;
    Rig r(p, {SendSpec{0.0, 20, 0.001, 928, 0}});
    REQUIRE(r.net.run(sec(5.0)));
    const AccessPvcCounters& c = r.acc()->counters(0);
    CHECK(c.frames_offered == 20);
    CHECK(c.frames_discarded == 0);
    // The credit starts at zero, so nothing can leave before t = 0.1 s: the first four frames
    // fill the queue and the other sixteen find it full.
    CHECK(c.frames_queue_full == 16);
    CHECK(c.frames_sent == 4);
}

TEST_CASE("the per-PVC residual error rate is this PVC's own drop ratio", "[framerelay][policing]") {
    const AccessPvc p = pvc(16, 64'000, 6400, 3200);
    Rig r(p, {SendSpec{0.0, 20, 0.005, 928, 0}});
    REQUIRE(r.net.run(sec(0.5)));
    const auto rer = r.net.stat(r.a, stat_name::kPvcResidualErrorRate, 0);
    // One sample per frame the policer tested - all twenty, not only the eleven it dropped:
    // the reference writes this series from the conformance test, once per call. The ratio
    // climbs as drops accumulate and ends at 11/20.
    REQUIRE(rer.size() == 20);
    CHECK(rer.front().value == 0.0);
    CHECK(rer.back().value == 11.0 / 20.0);
    for (std::size_t k = 1; k < rer.size(); ++k) CHECK(rer[k].value >= rer[k - 1].value);
}

TEST_CASE("F4 a frame is charged to the interval the line is given to it, not the one it arrived in",
          "[framerelay][policing]") {
    // `frms_higher_layer_frame_enqueue` (frms_frad_conn_v2.pr.c:819-849) only enqueues; the
    // conformance test is in `frms_frame_transmit_handler` and runs only when the port is free
    // (`:881`, `:959`). A frame that arrives while the port is busy therefore waits uncharged and
    // is tested against whichever measurement interval is current when the line is actually given
    // to it. We charged the policer the moment the higher layer handed the packet down. Finding F4.
    //
    // Bc = 6400, Be = 0, T = 0.1 s, frames of 1000 bits, and ten of them handed down at the same
    // instant, 1.05 s, half way through an interval. The line is a T1, so each frame holds it for
    // 647.7 us and the ten cannot all be tested at 1.05. An eleventh is handed down at 1.15, in the
    // next interval.
    const AccessPvc p = pvc(16, 64'000, 6400, 0, 0, "policed");
    for (const SimEfficiency mode : {SimEfficiency::TimerManagement, SimEfficiency::None}) {
        INFO(to_string(mode));
        Rig r(p, {SendSpec{1.05, 10, 0, 928, 0}, SendSpec{1.15, 1, 0, 928, 0}});
        set_sim_efficiency(r.net.network(), mode);
        REQUIRE(r.net.run(sec(2.0)));
        const PolicerCounters& pc = r.acc()->policer_counters(0);
        CHECK(pc.frames_offered == 11);
        // Six fit the interval that was current at 1.05 (6000 <= 6400) and the seventh does not.
        // The other three are not charged to it at all: they are still queued when it closes, and
        // they are tested, with the eleventh, in the interval the eleventh arrives in.
        CHECK(pc.frames_conforming == 10);
        CHECK(pc.frames_tagged == 0);
        CHECK(pc.frames_discarded == 1);
        REQUIRE(r.far().rx.size() == 10);

        // And the shape of it on the line: six frames back to back from 1.05, then nothing,
        // because the reference's handler ends at the discard -- the port is left free and the
        // queue waits for the next thing that calls the handler. **That is not the measurement
        // timer** (finding F14, 2026-12-22): `frms_frame_transmit_handler ()` at `:2612` is inside
        // the shaping branch of `timer_reset`, and a policing connection's timer only resets the
        // counter (`:2614-2629`). This case used to assert the seventh arrival at 1.101295, one
        // T1 frame time after the boundary at 1.1; the three wait for the frame at 1.15 instead,
        // with a timer running or without one.
        CHECK(r.far().rx[0].time.seconds() == Approx(1.051295).epsilon(1e-5));
        CHECK(r.far().rx[5].time.seconds() == Approx(1.054534).epsilon(1e-5));
        CHECK(r.far().rx[6].time.seconds() == Approx(1.151295).epsilon(1e-5));
        CHECK(r.far().rx[9].time.seconds() == Approx(1.153239).epsilon(1e-5));
        CHECK(r.far().rx[6].time - r.far().rx[5].time > sec(0.09));
    }

    // Without the eleventh frame nothing ever calls the handler again, and the three are still
    // queued at the end of the run.
    Rig stalled(p, {SendSpec{1.05, 10, 0, 928, 0}});
    set_sim_efficiency(stalled.net.network(), SimEfficiency::None);
    REQUIRE(stalled.net.run(sec(2.0)));
    CHECK(stalled.acc()->policer_counters(0).frames_offered == 7);
    CHECK(stalled.acc()->policer_counters(0).frames_conforming == 6);
    CHECK(stalled.far().rx.size() == 6);
}

TEST_CASE("F8 two PVCs on one port arbitrate for it, they do not share one queue",
          "[framerelay][policing]") {
    // Each reference connection process owns its own `frames_to_be_transmitted_lptr`; the port
    // carries `currently_transmitting` and a list of the processes that found it busy
    // (frms_frad_conn_v2.pr.c:987-996), and a completion grants the port to the head of that list,
    // one frame per grant (`:2644-2690`). We kept one FIFO per port and served it in frame arrival
    // order. Finding F8.
    //
    // For most traffic the two agree, because a PVC registers once per frame it could not send and
    // the registrations are therefore in the same order as the frames. They part company where the
    // port stalls: the reference's handler ends on a discard with the port free and nothing
    // retrying, and the next thing to call a handler is a frame from above - which belongs to ONE
    // PVC and transmits that PVC's own head, not the port's oldest frame.
    //
    // **Rewritten on 2026-12-22 for finding F14.** This case had a measurement timer do the
    // restarting. A policing connection's timer does not call the transmit handler
    // (frms_frad_conn_v2.pr.c:2614-2629), so with the twenty frames below and nothing else the port
    // stays stalled to the end of the run with fourteen frames queued; the last block asserts
    // that. An extra frame for PVC 0 at 1.23 s is what moves it. (Not at 1.2 s: that is a boundary of
    // the interval lattice, where the two modes decide a frame differently; test_sim_efficiency.cpp.)
    //
    // Two policed PVCs on one port, Bc 6400 and T 0.1 s each, so six 1000-bit frames fit an
    // interval and the seventh does not. PVC 1 is handed ten frames at 1.05 s and PVC 0 ten
    // straight after, so every frame of PVC 0 is behind every frame of PVC 1 in arrival order.
    AccessConfig ca;
    ca.pvcs = {pvc(16, 64'000, 6400, 0, 0, "p0"), pvc(17, 64'000, 6400, 0, 0, "p1")};
    ca.default_rate_bps = kRateT1;
    AccessConfig cb;
    cb.pvcs = {pvc(100, 0, 0, 0, 0), pvc(101, 0, 0, 0, 0)};
    cb.default_rate_bps = kRateT1;
    SwitchConfig cs;
    cs.port_count = 2;
    cs.default_rate_bps = kRateT1;
    cs.table = {{0, 16, 1, 100}, {0, 17, 1, 101}, {1, 100, 0, 16}, {1, 101, 0, 17}};

    for (const SimEfficiency mode : {SimEfficiency::TimerManagement, SimEfficiency::None}) {
        INFO(to_string(mode));
        Net net;
        const ObjId a = net.add_access("a", ca, 1,
                                       {SendSpec{1.05, 10, 0, 928, 1}, SendSpec{1.05, 10, 0, 928, 0},
                                        SendSpec{1.23, 1, 0, 928, 0}}).fr;
        const ObjId b = net.add_access("b", cb, 1).fr;
        const ObjId s = net.add_switch("s", cs);
        REQUIRE(net.link(a, 0, s, 0, SimTime{}));
        REQUIRE(net.link(s, 1, b, 0, SimTime{}));
        set_sim_efficiency(net.network(), mode);
        REQUIRE(net.run(sec(2.0)));

        // PVC 1: six, the seventh dropped, and the three behind it sent after the restart. PVC 0:
        // its own first six, the seventh dropped at the second stall, and four still queued.
        const FrAccess* pa = net.access_process("a");
        REQUIRE(pa != nullptr);
        CHECK(pa->counters(1).frames_sent == 9);
        CHECK(pa->counters(1).frames_discarded == 1);
        CHECK(pa->counters(0).frames_sent == 6);
        CHECK(pa->counters(0).frames_discarded == 1);

        const std::vector<Rx>& rx = net.access("b").hooks->rx;
        REQUIRE(rx.size() == 15);
        std::string order;
        for (const Rx& x : rx) order += static_cast<char>('0' + (x.dlci - 100));
        // Six of PVC 1, then ONE of PVC 0 - its own head, sent by its own handler when its frame
        // at 1.23 s arrived, while three frames of PVC 1 that are older than every frame of PVC 0
        // were still queued - then those three, granted the port in the order they registered
        // for it, then five more of PVC 0. Serving one queue in arrival order gives
        // "111111111000000" instead.
        CHECK(order == "111111011100000");
        CHECK(rx[5].time.seconds() == Approx(1.054534).epsilon(1e-5));   // the last before the stall
        CHECK(rx[6].dlci == 100);
        CHECK(rx[6].time.seconds() == Approx(1.231295).epsilon(1e-5));   // the frame at 1.23 s
        CHECK(rx[7].dlci == 101);
    }

    // The twenty frames alone: the port stalls at PVC 1's seventh and nothing ever restarts it.
    // PVC 0 has a whole interval's allowance and a free line, and sends nothing.
    Net net;
    const ObjId a = net.add_access("a", ca, 1,
                                   {SendSpec{1.05, 10, 0, 928, 1}, SendSpec{1.05, 10, 0, 928, 0}}).fr;
    const ObjId b = net.add_access("b", cb, 1).fr;
    const ObjId s = net.add_switch("s", cs);
    REQUIRE(net.link(a, 0, s, 0, SimTime{}));
    REQUIRE(net.link(s, 1, b, 0, SimTime{}));
    set_sim_efficiency(net.network(), SimEfficiency::None);
    REQUIRE(net.run(sec(2.0)));
    const FrAccess* pa = net.access_process("a");
    REQUIRE(pa != nullptr);
    CHECK(pa->counters(1).frames_sent == 6);
    CHECK(pa->counters(1).frames_discarded == 1);
    CHECK(pa->counters(0).frames_sent == 0);
    CHECK(net.access("b").hooks->rx.size() == 6);
}

TEST_CASE("U3: Delay Variance divides by n, not n-1", "[framerelay][stats]") {
    // Finding U3. The reference's FRAD writes this statistic as
    // `oms_stat_variance_obtain (frms_global_ete_stat_ptr)`
    // (frelay/frms_frad_conn_v2.pr.c:2373, and the per-PVC one at :2383), and that function
    // (utilities/oms/oms_stat_support.ex.c:140-176) is the POPULATION variance:
    // `sample_sq_sum/n - average*average`, with n on both terms. Ours was the unbiased Welford
    // variance, m2/(n-1) -- the reference's value times n/(n-1), so twice ours at n = 2.
    //
    // The expectation is derived from the model's own `Delay (sec)` series with the reference's
    // formula, sample by sample, so nothing is fitted to what the code happens to produce.
    // Frames of four different sizes, so the end-to-end delays really do differ and the n
    // against n-1 difference is a difference in magnitude rather than in round-off sign.
    const AccessPvc p = pvc(16, 64'000, 6400, 3200);
    Rig r(p, {SendSpec{0.00, 2, 0.02, 400, 0},
              SendSpec{0.05, 2, 0.02, 1600, 0},
              SendSpec{0.10, 2, 0.02, 800, 0},
              SendSpec{0.15, 2, 0.02, 3200, 0}});
    REQUIRE(r.net.run(sec(1.0)));
    const auto delays = r.net.network().global_stat(stat_name::kDelay);
    const auto variances = r.net.network().global_stat(stat_name::kDelayVariance);
    REQUIRE(delays.size() == 8);
    // The samples must actually spread, or this test would pass under either convention.
    REQUIRE(delays.front().value != delays.back().value);
    REQUIRE(variances.size() == delays.size());
    double sum = 0, sum_sq = 0;
    for (std::size_t k = 0; k < delays.size(); ++k) {
        sum += delays[k].value;
        sum_sq += delays[k].value * delays[k].value;
        const double n = static_cast<double>(k + 1);
        const double average = sum / n;
        double expect = sum_sq / n - average * average;
        if (expect < 0.0 && expect > -1E-12) expect = 0.0;
        CHECK(variances[k].value == Approx(expect));
        CHECK(variances[k].time == delays[k].time);
    }
    // The first sample of a variance is 0 on both sides -- x*x - x*x -- and the second is a
    // quarter of the squared difference, where n-1 would make it a half. Pinned explicitly so a
    // regression to the unbiased form cannot hide inside the loop above.
    CHECK(variances[0].value == Approx(0.0).margin(1e-18));
    // The last sample, written out in full: population variance over all eight delays, which is
    // seven eighths of the unbiased one.
    double s8 = 0, q8 = 0;
    for (const auto& sm : delays) {
        s8 += sm.value;
        q8 += sm.value * sm.value;
    }
    const double mean8 = s8 / 8.0;
    const double population = q8 / 8.0 - mean8 * mean8;
    const double unbiased = population * 8.0 / 7.0;
    REQUIRE(population > 1e-12);  // a real spread, not a round-off artefact
    CHECK(variances.back().value == Approx(population));
    CHECK(variances.back().value != Approx(unbiased));
}

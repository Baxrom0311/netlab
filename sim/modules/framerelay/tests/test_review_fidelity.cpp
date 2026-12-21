// Cases added by the reference-fidelity review of this module. Each one fails against the code
// as it was first written and passes against the fixes beside it, or pins behaviour that the
// module document used to describe wrongly so that nobody "corrects" the code away from the
// reference.
#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <algorithm>

#include "frnet.hpp"
#include "netlab/framerelay/policer.hpp"

using namespace netlab::framerelay;
using Catch::Approx;
using namespace netlab::framerelay::testing;

namespace {
PvcRate rate(double cir, double bc, double be) { return PvcRate{cir, bc, be}; }
}  // namespace

// ---- the interval lattice ----------------------------------------------------------------------

TEST_CASE("a frame on a Tc boundary does not push the interval lattice into the future",
          "[framerelay][policer][review]") {
    // Both a frame and the Tc self-interrupt can fall on the same picosecond, and which the
    // kernel delivers first depends on the module's object id - a node whose application module
    // was created before its `fr` module gets the frame first. In that order `offer` closes the
    // interval through its lazy path and the timer's `close_interval` then arrives for an
    // interval that is already closed.
    Policer p(rate(1000, 1000, 0), netlab::SimTime{});
    REQUIRE(p.interval() == SimTime::from_seconds(1.0));

    // Nothing in the first interval; a 400-bit frame at exactly 1.0 s opens the second.
    CHECK(p.offer(SimTime::from_seconds(1.0), 400) == PolicerVerdict::Conforming);
    CHECK(p.interval_start() == SimTime::from_seconds(1.0));
    CHECK(p.bit_usage_counter() == 400);

    // The Tc timer of the same instant. It must report what the interval that just ended
    // reached - zero, because nothing was offered in [0, 1) - and must leave both the lattice
    // and the 400 bits of the interval that has just opened alone.
    CHECK(p.close_interval(SimTime::from_seconds(1.0)) == 0);
    CHECK(p.interval_start() == SimTime::from_seconds(1.0));
    CHECK(p.next_interval_start() == SimTime::from_seconds(2.0));
    CHECK(p.bit_usage_counter() == 400);
    CHECK(p.counters().intervals_closed == 1);

    // And the rest of the interval is judged against those 400 bits: 400 + 700 > Bc.
    CHECK(p.offer(SimTime::from_seconds(1.5), 700) == PolicerVerdict::Discard);
    // The lattice still lines up, so the next boundary is seen where it should be.
    CHECK(p.offer(SimTime::from_seconds(2.0), 1000) == PolicerVerdict::Conforming);
    CHECK(p.interval_start() == SimTime::from_seconds(2.0));
}

TEST_CASE("the Bit Usage Counter sample of a boundary frame's interval is the closing total",
          "[framerelay][policer][review]") {
    // Same ordering, with traffic in the interval that closes: the sample must be the 900 bits
    // the closing interval carried, not the first frame of the next one.
    Policer p(rate(10'000, 10'000, 0), netlab::SimTime{});
    CHECK(p.offer(SimTime::from_seconds(0.5), 900) == PolicerVerdict::Conforming);
    CHECK(p.offer(SimTime::from_seconds(1.0), 400) == PolicerVerdict::Conforming);
    CHECK(p.close_interval(SimTime::from_seconds(1.0)) == 900);
    CHECK(p.bit_usage_counter() == 400);
}

TEST_CASE("a timer that fires inside an interval leaves the lattice anchored",
          "[framerelay][policer][review]") {
    Policer p(rate(1000, 1000, 0), netlab::SimTime{});
    CHECK(p.offer(SimTime::from_seconds(0.2), 500) == PolicerVerdict::Conforming);
    CHECK(p.close_interval(SimTime::from_seconds(0.4)) == 500);
    CHECK(p.bit_usage_counter() == 0);
    // The anchor has not moved, so the real boundary at 1.0 s is still the next one.
    CHECK(p.interval_start() == netlab::SimTime{});
    CHECK(p.next_interval_start() == SimTime::from_seconds(1.0));
}

TEST_CASE("a measurement interval shorter than a picosecond still ends", "[framerelay][policer][review]") {
    // Bc/CIR is a ratio of two doubles in the reference and a picosecond count here. A ratio
    // below half a picosecond rounds to zero, and an interval of zero never ends: the counter
    // would never be reset and the PVC would discard everything after the first Bc + Be bits
    // for the whole run. The shortest interval this clock can express is one picosecond.
    const PvcRate tiny = rate(1e15, 1, 0);
    REQUIRE(classify(tiny) == RateMode::Policed);
    CHECK(measurement_interval(tiny) == SimTime::from_ps(1));
    Policer p(tiny, netlab::SimTime{});
    CHECK(p.interval().ps() == 1);
    CHECK(p.next_interval_start() == SimTime::from_ps(1));
    // One bit fits in Bc; the second does not - until the next picosecond, which does arrive.
    CHECK(p.offer(netlab::SimTime{}, 1) == PolicerVerdict::Conforming);
    CHECK(p.offer(netlab::SimTime{}, 1) == PolicerVerdict::Discard);
    CHECK(p.offer(SimTime::from_ps(1), 1) == PolicerVerdict::Conforming);
    CHECK(p.counters().intervals_closed == 1);
}

// ---- zero CIR with traffic shaping -------------------------------------------------------------

namespace {

// One access node, one switch, one far end - the shape the policing tests use.
struct Line {
    Net net;
    ObjId a = kInvalidObjId, b = kInvalidObjId, s = kInvalidObjId;

    Line(const AccessPvc& a_pvc, std::vector<SendSpec> sends, const AccessConfig& extra = {}) {
        AccessConfig ca = extra;
        ca.pvcs = {a_pvc};
        ca.default_rate_bps = kRateT1;
        AccessConfig cb;
        cb.pvcs = {pvc(100, 0, 0, 0, 0)};
        cb.default_rate_bps = kRateT1;
        SwitchConfig cs;
        cs.port_count = 2;
        cs.default_rate_bps = kRateT1;
        cs.table = {{0, a_pvc.dlci, 1, 100}, {1, 100, 0, a_pvc.dlci}};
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

TEST_CASE("a zero-CIR PVC with traffic shaping configured still sends", "[framerelay][policing][review]") {
    // A zero-CIR PVC has no measurement interval, so there is no Tc timer and no credit ever
    // accrues. The reference's transmit handler tests for the zero-CIR case before it looks at
    // the credit and sends the frame straight out with DE set; a credit-gated zero-CIR PVC
    // would be a black hole that swallows every frame for the whole run.
    AccessPvc p = pvc(16, 0, 0, 0, 0, "zero cir shaped");
    p.traffic_shaping = true;
    Line r(p, {SendSpec{0.0, 20, 0.001, 928, 0}});
    REQUIRE(r.net.run(sec(2.0)));

    const AccessPvcCounters& c = r.acc()->counters(0);
    CHECK(c.frames_offered == 20);
    CHECK(c.frames_sent == 20);
    CHECK(c.frames_discarded == 0);
    CHECK(c.frames_queue_full == 0);
    // Every frame arrives, and every one of them is discard eligible, which is what zero CIR
    // means whether shaping is configured on the PVC or not.
    const AppHooks& far = r.far();
    REQUIRE(far.rx.size() == 20);
    CHECK(std::all_of(far.rx.begin(), far.rx.end(), [](const Rx& x) { return x.de; }));
    CHECK(r.acc()->policer_counters(0).frames_tagged == 20);
}

TEST_CASE("a parameter set the reference coerces to zero CIR is not a black hole under shaping",
          "[framerelay][policing][review]") {
    // CIR above zero with Bc zero has no interval to measure over: the reference logs it and
    // coerces the PVC to zero CIR. Under shaping that must still send, for the same reason.
    AccessPvc p = pvc(16, 64'000, 0, 0, 0, "invalid shaped");
    p.traffic_shaping = true;
    p.shaping_queue_frames = 4;
    Line r(p, {SendSpec{0.0, 10, 0.001, 928, 0}});
    REQUIRE(r.net.run(sec(2.0)));
    CHECK(r.acc()->counters(0).frames_sent == 10);
    CHECK(r.acc()->counters(0).frames_queue_full == 0);
}

// ---- the oversize payload ----------------------------------------------------------------------

TEST_CASE("Maximum Frame Size counts the frame's own overhead and defaults to the reference's value",
          "[framerelay][encap][review]") {
    // The limit is on the whole frame, so the largest payload is 8 * octets - 72 bits. With the
    // default of 4032 octets that is 32256 - 72 = 32184 bits; one bit more is refused.
    AccessConfig cfg;
    CHECK(cfg.max_frame_octets == 4032);
    const std::uint64_t max_payload = 8ull * cfg.max_frame_octets - kFrameOverheadBits;
    REQUIRE(max_payload == 32'184);

    AccessPvc p = pvc(16, 0, 0, 0, 0, "wide");
    Line r(p, {SendSpec{0.0, 1, 0, max_payload, 0}, SendSpec{0.1, 1, 0, max_payload + 1, 0}});
    REQUIRE(r.net.run(sec(1.0)));
    const AccessPvcCounters& c = r.acc()->counters(0);
    CHECK(c.frames_offered == 2);
    CHECK(c.frames_sent == 1);
    CHECK(c.frames_oversize == 1);
    // The one that fitted arrives charged for exactly the maximum frame size.
    const AppHooks& far = r.far();
    REQUIRE(far.rx.size() == 1);
    CHECK(far.rx.front().bits == max_payload);
}

TEST_CASE("a smaller Maximum Frame Size refuses correspondingly earlier", "[framerelay][encap][review]") {
    AccessConfig extra;
    extra.max_frame_octets = 300;  // above the 262-octet floor the reference requires
    AccessPvc p = pvc(16, 0, 0, 0, 0, "narrow");
    Line r(p, {SendSpec{0.0, 1, 0, 300 * 8 - kFrameOverheadBits, 0}, SendSpec{0.1, 1, 0, 300 * 8, 0}}, extra);
    REQUIRE(r.net.run(sec(1.0)));
    CHECK(r.acc()->counters(0).frames_sent == 1);
    CHECK(r.acc()->counters(0).frames_oversize == 1);
    CHECK(r.acc()->config().max_frame_octets == 300);
}

// ---- the per-PVC residual error rate -----------------------------------------------------------

TEST_CASE("the per-PVC residual error rate is over the frames the policer tested",
          "[framerelay][policing][review]") {
    // An oversize payload never reaches the policer, so it must appear in neither the numerator
    // nor the denominator of this PVC's error rate: the reference writes the series from the
    // conformance test's own frame counts.
    //
    // Bc = 6400, Be = 3200, T = 0.1 s, frames of 1000 bits: of the ten frames offered inside
    // one interval, 6 conform, 3 are tagged and 1 is dropped. One further payload is oversize.
    AccessConfig extra;
    extra.max_frame_octets = 300;
    AccessPvc p = pvc(16, 64'000, 6400, 3200, 0, "policed");
    Line r(p, {SendSpec{0.0, 10, 0.001, 928, 0}, SendSpec{0.05, 1, 0, 300 * 8, 0}}, extra);
    REQUIRE(r.net.run(sec(0.5)));

    const AccessPvcCounters& c = r.acc()->counters(0);
    CHECK(c.frames_offered == 11);
    CHECK(c.frames_oversize == 1);
    CHECK(c.frames_discarded == 1);
    const auto rer = r.net.stat(r.a, stat_name::kPvcResidualErrorRate, 0);
    // One sample per tested frame - ten, not eleven and not one.
    REQUIRE(rer.size() == 10);
    CHECK(rer.front().value == 0.0);
    CHECK(rer.back().value == 1.0 / 10.0);
}

TEST_CASE("a zero-CIR PVC writes no residual error rate at all", "[framerelay][policing][review]") {
    AccessPvc p = pvc(16, 0, 0, 0, 0, "zero cir");
    Line r(p, {SendSpec{0.0, 20, 0.001, 928, 0}});
    REQUIRE(r.net.run(sec(1.0)));
    CHECK(r.net.stat(r.a, stat_name::kPvcResidualErrorRate, 0).empty());
}

// ---- the frame on the wire is not in the buffer ------------------------------------------------

TEST_CASE("F2 the occupancy the discard ladder reads excludes the frame being serialised",
          "[framerelay][congestion][review]") {
    // `frms_switch_v2.pr.m` removes the head-of-queue frame when transmission STARTS, not when it
    // finishes: the model holds exactly two `op_subq_pk_remove (..., OPC_QPOS_HEAD)` calls, at byte
    // offsets 59019 (an idle port taking its first frame) and 62687 (the next frame, on
    // completion), and it never calls `op_subq_pk_access` at all. So the frame on the wire is
    // gone from the subqueue and `OPC_QSTAT_BITSIZE` -- which is what the insert-time ladder reads
    // at byte offset 28733 -- never counts it.
    //
    // Ten 1000-bit frames, 1 us apart, into a 10 000-bit buffer draining at DS0 rate, so nothing
    // leaves during the burst. The first frame goes straight onto the wire and out of the buffer,
    // so the tenth arrival sees 8000 bits: under `Start discarding all frames` at 9000, and it is
    // queued. Counting the frame on the wire would put that arrival at 9000 exactly and throw it
    // away -- the whole ladder shifted one frame early, on every backlogged port.
    Net net;
    AccessConfig ca;
    ca.pvcs = {pvc(16, 1e9, 1e9, 0, 0, "A to B")};
    ca.default_rate_bps = kRateT1;
    AccessConfig cb;
    cb.pvcs = {pvc(100, 0, 0, 0, 0, "B to A")};
    cb.default_rate_bps = kRateDs0;
    SwitchConfig cs;
    cs.port_count = 2;
    cs.port_rate_bps = {kRateT1, kRateDs0};
    cs.buffer_capacity_bits = 10'000;
    cs.table = {{0, 16, 1, 100}, {1, 100, 0, 16}};
    const ObjId a = net.add_access("a", ca, 1, {SendSpec{0.0, 10, 1e-6, 928, 0}}).fr;
    const ObjId b = net.add_access("b", cb, 1).fr;
    const ObjId s = net.add_switch("s", cs);
    REQUIRE(net.link(a, 0, s, 0, SimTime{}));
    REQUIRE(net.link(s, 1, b, 0, SimTime{}));
    REQUIRE(net.run(sec(1.0)));

    const FrSwitch* sw = net.switch_process("s");
    REQUIRE(sw != nullptr);
    const SwitchCounters& c = sw->counters();
    CHECK(c.frames_in == 10);
    // Every one of the ten is queued. With the frame on the wire counted, the tenth would be the
    // one refused.
    CHECK(c.dropped_buffer_full == 0);
    CHECK(c.dropped_total() == 0);
    CHECK(c.frames_out == 10);
    // The ninth arrival is the first to see 7000, so two of the ten are marked, not three.
    CHECK(c.de_set_by_network == 2);
    CHECK(net.access("b").hooks->rx.size() == 10);
}

TEST_CASE("F6 the falling edge is evaluated after the next frame has left for the wire",
          "[framerelay][congestion][review]") {
    // The reference's only call to `frms_switch_subq_congestion_param_update` -- the model carries
    // four occurrences of the name and three of them are the forward declaration, the definition
    // and its own `FIN` macro -- sits immediately AFTER the `op_subq_pk_remove` at byte offset
    // 62687. So it reads the buffer with the next frame already taken out for transmission, and a
    // falling-edge crossing happens one frame earlier than it would if the buffer were read first.
    //
    // Same ten-frame burst as above. Nine frames are left queued behind the one on the wire, and
    // each completion hands the wire the next frame before the ladder is re-read, so the n-th
    // completion reads (9 - n) * 1000 bits. `Disable congestion status` is 0.5 of the buffer, so
    // the flag clears at the fifth completion, where 4000 is the first reading under 5000.
    // Reading the buffer BEFORE the removal would see (10 - n) * 1000 instead -- 5000 at the fifth
    // completion, which is not under 5000 -- so the flag would survive it and clear at the sixth,
    // one frame late. The two readings differ at every completion; this is the one where they
    // fall on opposite sides of a threshold.
    Net net;
    AccessConfig ca;
    ca.pvcs = {pvc(16, 1e9, 1e9, 0, 0, "A to B")};
    ca.default_rate_bps = kRateT1;
    AccessConfig cb;
    cb.pvcs = {pvc(100, 0, 0, 0, 0, "B to A")};
    cb.default_rate_bps = kRateDs0;
    SwitchConfig cs;
    cs.port_count = 2;
    cs.port_rate_bps = {kRateT1, kRateDs0};
    cs.buffer_capacity_bits = 10'000;
    cs.table = {{0, 16, 1, 100}, {1, 100, 0, 16}};
    const ObjId a = net.add_access("a", ca, 1, {SendSpec{0.0, 10, 1e-6, 928, 0}}).fr;
    const ObjId b = net.add_access("b", cb, 1).fr;
    const ObjId s = net.add_switch("s", cs);
    REQUIRE(net.link(a, 0, s, 0, SimTime{}));
    REQUIRE(net.link(s, 1, b, 0, SimTime{}));

    // Stop between the fifth completion (78.128 ms) and the sixth (93.753 ms).
    REQUIRE(net.run(sec(0.085)));

    const FrSwitch* sw = net.switch_process("s");
    REQUIRE(sw != nullptr);
    // The ninth arrival took the buffer to `Enable congestion status` (7000), so the flag was set
    // during the burst; by the fifth completion it is clear again.
    CHECK_FALSE(sw->congested(1));
    CHECK(sw->counters().frames_out == 5);
}

TEST_CASE("F7 the congestion status carries the evaluated buffer's band, not the latched flag",
          "[framerelay][congestion][review]") {
    // Every write of `Frame Relay.Network Congestion Status` in the reference's switch model
    // passes a literal for the subqueue in hand: TRUE in each congested band of
    // `frms_switch_subq_insert_status` (byte offsets 29289, 30964, 32267, 34431), TRUE on each
    // branch of `frms_switch_subq_congestion_param_update` that stays above
    // `Disable congestion status` (37716, 38764, 39642), TRUE when an ECN bit is set (40792,
    // 41935), FALSE at registration (19872), FALSE under `Disable congestion status` (36751), and
    // FALSE in the band under `Enable congestion status` (35638/35761). That last one is reached
    // while `congestion_status[subq_num]` is still TRUE, so the statistic and the flag that drives
    // FECN and BECN deliberately disagree. Finding F7.
    //
    // The same topology as F2 and F6: A --T1-- S --DS0-- B, buffer 10 000 bits, so the bands are
    // 7000 (congested), 8000 (discard DE), 9000 (discard all) going up and 7000 / 6000 / 5000
    // coming down. Ten 1000-bit frames 1 us apart fill it to 9000 (one on the wire, nine queued,
    // finding F2), which sets the flag; the DS0 then drains one frame every 15.625 ms. A single
    // extra frame is offered at 50 ms, by which time three have completed and the buffer holds
    // 6000 bits - under `Enable congestion status`, over `Disable congestion status`, flag still
    // set. The reference reports that arrival as UNCONGESTED and still puts FECN on it.
    Net net;
    AccessConfig ca;
    ca.pvcs = {pvc(16, 1e9, 1e9, 0, 0, "A to B")};
    ca.default_rate_bps = kRateT1;
    AccessConfig cb;
    cb.pvcs = {pvc(100, 0, 0, 0, 0, "B to A")};
    cb.default_rate_bps = kRateDs0;
    SwitchConfig cs;
    cs.port_count = 2;
    cs.port_rate_bps = {kRateT1, kRateDs0};
    cs.buffer_capacity_bits = 10'000;
    cs.table = {{0, 16, 1, 100}, {1, 100, 0, 16}};
    const ObjId a =
        net.add_access("a", ca, 1, {SendSpec{0.0, 10, 1e-6, 928, 0}, SendSpec{0.050, 1, 0.0, 928, 0}}).fr;
    const ObjId b = net.add_access("b", cb, 1).fr;
    const ObjId s = net.add_switch("s", cs);
    REQUIRE(net.link(a, 0, s, 0, SimTime{}));
    REQUIRE(net.link(s, 1, b, 0, SimTime{}));
    // Stop after the 50 ms arrival and before the fourth completion at 62.503 ms.
    REQUIRE(net.run(sec(0.055)));

    const FrSwitch* sw = net.switch_process("s");
    REQUIRE(sw != nullptr);
    // The flag is still set: three completions have read 6000, 7000 and 8000 bits, all of them
    // over `Disable congestion status`, so nothing has cleared it.
    CHECK(sw->congested(1));
    // And the frame offered at 50 ms was given FECN by that still-set flag, in the same arrival
    // in which the statistic reported the band as uncongested. Two frames in all carry it: the
    // tenth of the burst, which arrived just after the ninth had crossed 7000, and this one.
    CHECK(sw->counters().fecn_set == 2);

    const auto samples = net.network().global_stat(stat_name::kNetworkCongestionStatus);
    REQUIRE(samples.size() == 3);
    CHECK(samples[0].value == 0.0);  // registration
    CHECK(samples[0].time == SimTime{});
    CHECK(samples[1].value == 1.0);  // the burst crossing `Enable congestion status`
    CHECK(samples[2].value == 0.0);  // the 50 ms arrival, in the band under it, flag still set
    CHECK(samples[2].time == sec(0.050) + SimTime::from_seconds(1000.0 / kRateT1));
}

// ---- the discard ladder has no hysteresis ------------------------------------------------------

TEST_CASE("the discard decision is taken from the buffer's occupancy and from nothing else",
          "[framerelay][congestion][review]") {
    // The module document used to say the six thresholds form a hysteresis ladder for
    // discarding. They do not, here or in the reference: `Stop discarding all frames` and
    // `Stop discarding DE frames` only release the diagnostic flags, and the discard decision
    // reads the occupancy at the instant of arrival. A buffer that has been over
    // `Start discarding all frames` therefore accepts an unmarked frame again as soon as it is
    // back under that threshold - it does not wait for `Stop discarding all frames`.
    //
    // A --T1-- S --DS0-- B, buffer 10 000 bits, so the thresholds are 7000 (congested),
    // 8000 (discard DE), 9000 (discard all), and on the way down 7000 / 6000 / 5000.
    // A's PVC has so much headroom that its own policer never tags a frame, so every DE bit
    // seen is the switch's own and no frame ever arrives at the switch already marked.
    //
    // A offers 1000-bit frames 1 us apart, which is faster than the T1 can serialise them
    // (647 668 ns each: 1000 bits / 1 544 000 bit/s = 647.668 us) and far faster than the DS0
    // drains them (15.625 ms each). This comment said "647 668 ps" until 2026-12-22, a factor of
    // 1000 out, and the three absolute times below were computed from the wrong figure. The frame being
    // serialised is held OUTSIDE the buffer, as the reference holds it (finding F2), so the very
    // first frame is taken out again at once and the occupancy the n-th frame sees is
    // (n - 2) * 1000 bits from the second one on:
    //   frames 1, 2   see 0          -> queued, no DE
    //   frames 3..8   see 1000..6000 -> queued, no DE
    //   frame  9      sees 7000      -> queued, DE set by the network
    //   frame  10     sees 8000      -> not marked on arrival, so queued, DE set by the network
    //   frames 11, 12 see 9000       -> discarded, buffer full
    // The first frame reaches the switch at 0.647668 ms and finishes on the DS0 at 16.272668 ms,
    // which puts the second frame on the wire and takes the occupancy back to 8000; the second
    // finishes at 31.897668 ms. A thirteenth frame offered at 20 ms therefore
    // reaches the switch at 20.647668 ms with the buffer at 8000 - inside the band between
    // `Start discarding DE frames` and `Start discarding all frames`. Without hysteresis it is
    // queued and marked DE; with hysteresis on the discard-everything state it would be thrown
    // away, because the buffer has not been under 7000 since it passed 9000.
    Net net;
    AccessConfig ca;
    ca.pvcs = {pvc(16, 1e9, 1e9, 0, 0, "A to B")};
    ca.default_rate_bps = kRateT1;
    AccessConfig cb;
    cb.pvcs = {pvc(100, 0, 0, 0, 0, "B to A")};
    cb.default_rate_bps = kRateDs0;
    SwitchConfig cs;
    cs.port_count = 2;
    cs.port_rate_bps = {kRateT1, kRateDs0};
    cs.buffer_capacity_bits = 10'000;
    cs.table = {{0, 16, 1, 100}, {1, 100, 0, 16}};
    const ObjId a =
        net.add_access("a", ca, 1, {SendSpec{0.0, 12, 1e-6, 928, 0}, SendSpec{0.02, 1, 0, 928, 0}}).fr;
    const ObjId b = net.add_access("b", cb, 1).fr;
    const ObjId s = net.add_switch("s", cs);
    REQUIRE(net.link(a, 0, s, 0, SimTime{}));
    REQUIRE(net.link(s, 1, b, 0, SimTime{}));
    REQUIRE(net.run(sec(1.0)));

    const FrSwitch* sw = net.switch_process("s");
    REQUIRE(sw != nullptr);
    const SwitchCounters& c = sw->counters();
    CHECK(c.frames_in == 13);
    // Exactly the two frames that arrived at 9000 bits were refused.
    CHECK(c.dropped_buffer_full == 2);
    CHECK(c.dropped_de == 0);  // nothing arrived at the switch already marked DE
    CHECK(c.dropped_no_pvc == 0);
    CHECK(c.dropped_total() == 2);
    // The thirteenth frame was accepted, which it could not have been under hysteresis.
    CHECK(c.frames_out == 11);
    // Frames 9, 10 and 13 arrived at or above 7000 bits, so the network marked three of them.
    CHECK(c.de_set_by_network == 3);

    const AppHooks& at_b = *net.access("b").hooks;
    REQUIRE(at_b.rx.size() == 11);
    CHECK(std::count_if(at_b.rx.begin(), at_b.rx.end(), [](const Rx& x) { return x.de; }) == 3);
    // The last frame to arrive is the thirteenth, and it is one of the marked ones.
    CHECK(at_b.rx.back().de);
    CHECK(net.stat(b, stat_name::kPvcDeStatus, 0).size() == 11);
    // Port 1's buffer ended empty, so the congested flag - the only pair with memory - cleared.
    CHECK_FALSE(sw->congested(1));
    CHECK_FALSE(sw->congested(0));
}

// ---- the delay statistics measure the application packet ---------------------------------------

TEST_CASE("the PVC delay is the payload's end-to-end delay, not the frame's",
          "[framerelay][review]") {
    // The reference measures `Frame Relay PVC.Delay (sec)` from the creation time of the
    // application packet it hands up, so everything the packet spent above the sending FRAD is
    // in the number. Here the source sits 4 ms away from its access module, which is 4 ms the
    // frame never saw: the frame is created when the FRAD receives the packet.
    //
    // A --T1-- S --T1-- B, no propagation on the FR links and nothing policed, so the only
    // delays are the 4 ms above A, the 4 ms above B, and three serialisations of a 1000-bit
    // frame at T1 (A to S, S to B) - A's and S's. The sample is written by B's FRAD before the
    // payload is handed up, so B's own 4 ms is not in it.
    const SimTime hop = SimTime::from_seconds(4e-3);
    const SimTime t1 = SimTime::from_seconds(1000.0 / kRateT1);
    Net net;
    AccessConfig ca;
    ca.pvcs = {pvc(16, 0, 0, 0, 0, "A to B")};
    ca.default_rate_bps = kRateT1;
    AccessConfig cb;
    cb.pvcs = {pvc(100, 0, 0, 0, 0, "B to A")};
    cb.default_rate_bps = kRateT1;
    SwitchConfig cs;
    cs.port_count = 2;
    cs.default_rate_bps = kRateT1;
    cs.table = {{0, 16, 1, 100}, {1, 100, 0, 16}};
    const ObjId a = net.add_access("a", ca, 1, {SendSpec{0.0, 1, 0, 928, 0}}, 0, hop).fr;
    const ObjId b = net.add_access("b", cb, 1, {}, 0, hop).fr;
    const ObjId s = net.add_switch("s", cs);
    REQUIRE(net.link(a, 0, s, 0, SimTime{}));
    REQUIRE(net.link(s, 1, b, 0, SimTime{}));
    REQUIRE(net.run(sec(1.0)));

    const auto delay = net.stat(b, stat_name::kPvcDelay, 0);
    REQUIRE(delay.size() == 1);
    // The payload was created at t = 0 and the sample is written at hop + 2 * t1.
    const double expected = (hop + t1 + t1).seconds();
    CHECK(delay[0].value == expected);
    // The frame itself was only created at `hop`, so the frame-based number would have been
    // 4 ms smaller - which is what this case is here to rule out.
    CHECK(delay[0].value > (t1 + t1).seconds());
    CHECK(delay[0].time == hop + t1 + t1);
    // The global series carries the same value.
    const auto global = net.network().global_stat(stat_name::kDelay);
    REQUIRE(global.size() == 1);
    CHECK(global[0].value == expected);
}

// ---- the utilization statistics are percentages, as square waves -------------------------------

TEST_CASE("Inbound Utilization is a percentage of the PVC's rate, over the frame's time on the line",
          "[framerelay][review]") {
    // The reference writes `Inbound Utilization` as 100 * frame bits / the rate the PVC is
    // measured against, starting when the frame's first bit arrived and ending now. It is a
    // percentage and it is per frame - not a fraction, and not bits accumulated over however
    // long it has been since the last sample.
    //
    // B's PVC is zero-CIR, so the rate it is measured against is its line rate; A's payloads are
    // 928 bits, so its frames are 1000 bits on the wire and B's port is a T1.
    //
    // The quantity is the PAYLOAD's size, not the frame's: the reference's receive side calls
    // `frms_frad_conn_thruput_stat_update` with the packet taken out of the `information` field
    // (`frms_frad_conn_v2.pr.c:2376`) where its send side passes the frame (`:1390`). So each
    // arrival is 100 * 928 / 1544000 % and the wave is 928/rate wide, not 1000. This test read
    // 1000 in both places until finding F5 was fixed; the numbers below are recomputed, not
    // extended.
    Net net;
    AccessConfig ca;
    ca.pvcs = {pvc(16, 0, 0, 0, 0, "A to B")};
    ca.default_rate_bps = kRateT1;
    AccessConfig cb;
    cb.pvcs = {pvc(100, 0, 0, 0, 0, "B to A")};
    cb.default_rate_bps = kRateT1;
    SwitchConfig cs;
    cs.port_count = 2;
    cs.default_rate_bps = kRateT1;
    cs.table = {{0, 16, 1, 100}, {1, 100, 0, 16}};
    const ObjId a = net.add_access("a", ca, 1, {SendSpec{0.0, 3, 0.01, 928, 0}}).fr;
    const ObjId b = net.add_access("b", cb, 1).fr;
    const ObjId s = net.add_switch("s", cs);
    REQUIRE(net.link(a, 0, s, 0, SimTime{}));
    REQUIRE(net.link(s, 1, b, 0, SimTime{}));
    REQUIRE(net.run(sec(1.0)));

    const SimTime tx = SimTime::from_seconds(928.0 / kRateT1);
    const auto in_util = net.stat(b, stat_name::kPvcInboundUtilization, 0);
    REQUIRE(in_util.size() == 6);
    for (std::size_t k = 0; k + 1 < in_util.size(); k += 2) {
        CHECK(in_util[k].value == 100.0 * 928.0 / kRateT1);
        CHECK(in_util[k + 1].value == 0.0);
        // The wave ends when the last bit arrived and began one serialisation earlier.
        CHECK(in_util[k + 1].time == in_util[k].time + tx);
    }
    // Throughput's rate form sits on the same span, and its unit form has one sample per frame.
    const auto tput_sec = net.stat(b, stat_name::kPvcThroughputBitsSec, 0);
    REQUIRE(tput_sec.size() == 6);
    for (std::size_t k = 0; k + 1 < tput_sec.size(); k += 2) {
        CHECK(tput_sec[k].value == 928.0);
        CHECK(tput_sec[k + 1].value == 0.0);
        CHECK(tput_sec[k + 1].time == tput_sec[k].time + tx);
    }
    const auto tput_bits = net.stat(b, stat_name::kPvcThroughputBits, 0);
    REQUIRE(tput_bits.size() == 3);
    for (const Sample& sm : tput_bits) CHECK(sm.value == 928.0);
    // A saw no inbound traffic at all, so its inbound series stayed empty.
    CHECK(net.stat(a, stat_name::kPvcInboundUtilization, 0).empty());

    // F5: the send side is the other quantity, on the same run. A's Load and `Outbound
    // Utilization` carry the 1000-bit FRAME, because `frms_send_frame_to_network` calls
    // `frms_frad_conn_load_stat_update` with the frame (`frms_frad_conn_v2.pr.c:1390`, the size
    // taken at `:1545`). The 72-bit gap between the two directions is the whole finding.
    const auto load_bits = net.stat(a, stat_name::kPvcLoadBits, 0);
    REQUIRE(load_bits.size() == 3);
    for (const Sample& sm : load_bits) CHECK(sm.value == 1000.0);
    const auto out_util = net.stat(a, stat_name::kPvcOutboundUtilization, 0);
    REQUIRE(out_util.size() == 6);
    for (std::size_t k = 0; k + 1 < out_util.size(); k += 2) CHECK(out_util[k].value == 100.0 * 1000.0 / kRateT1);
}

// ---- edges the rest of the suite does not reach ------------------------------------------------

TEST_CASE("a run of zero duration writes nothing and loses nothing", "[framerelay][review]") {
    AccessPvc p = pvc(16, 64'000, 6400, 3200, 0, "policed");
    Line r(p, {SendSpec{0.5, 5, 0.001, 928, 0}});
    // `run_until(0)` still lets every module's begsim interrupt run, so the models initialise
    // and register their statistics, but no frame is offered.
    REQUIRE(r.net.run(netlab::SimTime{}));
    const FrAccess* acc = r.acc();
    REQUIRE(acc != nullptr);
    CHECK(acc->pvc_count() == 1);
    CHECK(acc->counters(0).frames_offered == 0);
    CHECK(acc->counters(0).frames_sent == 0);
    CHECK(acc->policer(0)->bit_usage_counter() == 0);
    CHECK(r.net.stat(r.a, stat_name::kPvcLoadBits, 0).empty());
    CHECK(r.net.stat(r.a, stat_name::kPvcBitUsageCounter, 0).empty());
    CHECK(r.far().rx.empty());
}

TEST_CASE("an access module with a PVC and no link does not lose count of what it swallowed",
          "[framerelay][review]") {
    // Nothing is attached to port 0, so the frames are serialised and then sent into a stream
    // that does not exist. The module must still account for them rather than wedging.
    Net net;
    AccessConfig ca;
    ca.pvcs = {pvc(16, 0, 0, 0, 0, "nowhere")};
    const ObjId a = net.add_access("a", ca, 1, {SendSpec{0.0, 5, 0.001, 928, 0}}).fr;
    REQUIRE(net.run(sec(1.0)));
    const FrAccess* acc = net.access_process("a");
    REQUIRE(acc != nullptr);
    CHECK(acc->counters(0).frames_offered == 5);
    CHECK(acc->counters(0).frames_sent == 5);
    CHECK(acc->frames_without_pvc() == 0);
    CHECK(net.stat(a, stat_name::kPvcLoadPackets, 0).size() == 5);
    // Nothing came back, so the inbound series stayed empty.
    CHECK(net.stat(a, stat_name::kPvcThroughputPackets, 0).empty());
    CHECK(net.stat(a, stat_name::kPvcDeStatus, 0).empty());
}

TEST_CASE("a switch with no ports destroys what arrives and says so", "[framerelay][review]") {
    SwitchConfig cs;
    cs.port_count = 0;
    cs.table = {};
    Net net;
    AccessConfig ca;
    ca.pvcs = {pvc(16, 0, 0, 0, 0, "a")};
    const ObjId a = net.add_access("a", ca, 1, {SendSpec{0.0, 3, 0.001, 928, 0}}).fr;
    const ObjId s = net.add_switch("s", cs);
    // One port is still created for the module even when `Port Count` is zero, so the link can
    // be made; the switch's own tables are empty, which is the case under test.
    REQUIRE(net.link(a, 0, s, 0, SimTime{}));
    REQUIRE(net.run(sec(1.0)));
    const FrSwitch* sw = net.switch_process("s");
    REQUIRE(sw != nullptr);
    CHECK(sw->counters().frames_in == 3);
    CHECK(sw->counters().dropped_no_pvc == 3);
    CHECK(sw->counters().frames_out == 0);
    CHECK(sw->switch_table().empty());
}

TEST_CASE("an empty, a one-octet and a one-bit payload are charged the overhead plus themselves",
          "[framerelay][encap][review]") {
    AccessPvc p = pvc(16, 0, 0, 0, 0, "small");
    Line r(p, {SendSpec{0.0, 1, 0, 0, 0}, SendSpec{0.1, 1, 0, 8, 0}, SendSpec{0.2, 1, 0, 1, 0}});
    REQUIRE(r.net.run(sec(1.0)));
    // The payloads come back out of the frames unchanged, down to the odd single bit.
    const AppHooks& far = r.far();
    REQUIRE(far.rx.size() == 3);
    CHECK(far.rx[0].bits == 0);
    CHECK(far.rx[1].bits == 8);
    CHECK(far.rx[2].bits == 1);
    // And what went over the wire was the overhead plus the payload, bit for bit: an empty
    // frame is exactly the 72 bits of a Frame Relay frame with nothing in it.
    const FrSwitch* sw = r.net.switch_process("s");
    REQUIRE(sw != nullptr);
    CHECK(sw->counters().frames_in == 3);
    CHECK(sw->counters().bits_in == 3 * kFrameOverheadBits + 0 + 8 + 1);
    CHECK(r.acc()->counters(0).bits_sent == 3 * kFrameOverheadBits + 9);
}

TEST_CASE("a PVC configured with a reserved DLCI is kept, warned about, and dropped downstream",
          "[framerelay][review]") {
    // DLCI 10 is in the reserved range. The reference would log it and assign a DLCI over its
    // signalling; there is none here, so the PVC stays as configured and the mistake shows up as
    // a warning plus frames that no switch table can match. What must not happen is the PVC
    // quietly disappearing, which would change `pvc_count` and every PVC index after it.
    Net net;
    AccessConfig ca;
    ca.pvcs = {pvc(10, 0, 0, 0, 0, "reserved")};
    SwitchConfig cs;
    cs.port_count = 2;
    cs.table = {{0, 16, 1, 100}};
    const ObjId a = net.add_access("a", ca, 1, {SendSpec{0.0, 3, 0.001, 928, 0}}).fr;
    const ObjId s = net.add_switch("s", cs);
    REQUIRE(net.link(a, 0, s, 0, SimTime{}));
    REQUIRE(net.run(sec(1.0)));
    const FrAccess* acc = net.access_process("a");
    REQUIRE(acc != nullptr);
    CHECK(acc->pvc_count() == 1);
    CHECK(acc->counters(0).frames_sent == 3);
    CHECK(net.stat(a, stat_name::kPvcLoadPackets, 0).size() == 3);
    const FrSwitch* sw = net.switch_process("s");
    REQUIRE(sw != nullptr);
    CHECK(sw->counters().frames_in == 3);
    CHECK(sw->counters().dropped_no_pvc == 3);
    CHECK(sw->counters().frames_out == 0);
}

TEST_CASE("a frame for a PVC index the module does not have is destroyed, not sent on PVC 0",
          "[framerelay][review]") {
    // The request ICI names PVC index 3 on a module that has one PVC. The DLCI form of the same
    // request already refuses a PVC that does not exist rather than falling back to PVC 0; the
    // index form has to answer the same way, or a model with a wrong index would silently put
    // another application's traffic on the wrong PVC, with the wrong CIR and the wrong DLCI.
    Net net;
    AccessConfig ca;
    ca.pvcs = {pvc(16, 0, 0, 0, 0, "only")};
    const ObjId a = net.add_access("a", ca, 1, {SendSpec{0.0, 4, 0.001, 928, 3}}).fr;
    REQUIRE(net.run(sec(1.0)));
    const FrAccess* acc = net.access_process("a");
    REQUIRE(acc != nullptr);
    CHECK(acc->frames_without_pvc() == 4);
    CHECK(acc->counters(0).frames_offered == 0);
    CHECK(acc->counters(0).frames_sent == 0);
    CHECK(net.stat(a, stat_name::kPvcLoadPackets, 0).empty());
}

// ---- F9: the residual-error-rate denominator is per object, not per network --------------------

TEST_CASE("F9 the switch's residual-error-rate denominator is its own arrivals",
          "[framerelay][review]") {
    // Finding F9 reads the reference right: `num_frames_sent` is incremented in exactly one place
    // in the whole suite, `frms_send_frame_to_network` in the FRAD (`frms_frad_conn_v2.pr.c`, one
    // `num_frames_sent++`), and `frms_switch_v2.pr.m` carries three `num_frames_destroyed` sites
    // and ZERO `num_frames_sent` sites. The entry's observable does not follow from it, and this
    // case is the measurement that says so.
    //
    // A --T1-- S1 --DS0-- S2 --T1-- B. S1's buffer is 10 000 bits and its outgoing port is a DS0,
    // so it discards; S2's outgoing port is a T1 and drains faster than the DS0 fills it, so S2
    // discards nothing while still seeing every frame that got through S1.
    Net net;
    AccessConfig ca;
    ca.pvcs = {pvc(16, 1e9, 1e9, 0, 0, "A to B")};  // so much headroom that A's policer never acts
    ca.default_rate_bps = kRateT1;
    AccessConfig cb;
    cb.pvcs = {pvc(200, 0, 0, 0, 0, "B to A")};
    cb.default_rate_bps = kRateT1;
    SwitchConfig c1;
    c1.port_count = 2;
    c1.port_rate_bps = {kRateT1, kRateDs0};
    c1.buffer_capacity_bits = 10'000;
    c1.table = {{0, 16, 1, 100}, {1, 100, 0, 16}};
    SwitchConfig c2;
    c2.port_count = 2;
    c2.port_rate_bps = {kRateDs0, kRateT1};
    c2.buffer_capacity_bits = 10'000;
    c2.table = {{0, 100, 1, 200}, {1, 200, 0, 100}};
    const ObjId a = net.add_access("a", ca, 1, {SendSpec{0.0, 40, 1e-6, 928, 0}}).fr;
    const ObjId b = net.add_access("b", cb, 1).fr;
    const ObjId s1 = net.add_switch("s1", c1);
    const ObjId s2 = net.add_switch("s2", c2);
    (void)a;
    (void)b;
    (void)s1;
    (void)s2;
    REQUIRE(net.link(a, 0, s1, 0, SimTime{}));
    REQUIRE(net.link(s1, 1, s2, 0, SimTime{}));
    REQUIRE(net.link(s2, 1, b, 0, SimTime{}));
    REQUIRE(net.run(sec(5.0)));

    const FrSwitch* sw1 = net.switch_process("s1");
    const FrSwitch* sw2 = net.switch_process("s2");
    const FrAccess* acc = net.access_process("a");
    REQUIRE(sw1 != nullptr);
    REQUIRE(sw2 != nullptr);
    REQUIRE(acc != nullptr);

    // The FRAD sent every frame it was given and destroyed none of them, so every sample in the
    // global series was written by a switch.
    CHECK(acc->counters(0).frames_sent == 40);
    CHECK(acc->counters(0).frames_discarded == 0);
    // Only the first switch discarded, and the second saw every frame that survived.
    CHECK(sw1->counters().dropped_total() > 0);
    CHECK(sw2->counters().dropped_total() == 0);
    CHECK(sw2->counters().frames_in == sw1->counters().frames_out);

    const auto rer = net.network().global_stat(stat_name::kResidualErrorRate);
    // One sample per destroyed frame, all of them S1's.
    REQUIRE(rer.size() == sw1->counters().dropped_total());
    // And the value is S1's own destroyed over S1's own arrivals. Because every frame the FRAD
    // sent reached S1, that denominator IS the reference's `num_frames_sent`, so the number
    // agrees with the reference's here even though S2 counted the same frames into ITS
    // denominator: the two accumulators never meet (deviation FR-D3). Nothing is "diluted by the
    // hop count".
    const double expect = static_cast<double>(sw1->counters().dropped_total()) /
                          static_cast<double>(sw1->counters().frames_in);
    CHECK(rer.back().value == Approx(expect));
    CHECK(rer.back().value == Approx(static_cast<double>(sw1->counters().dropped_total()) / 40.0));
}

TEST_CASE("F9 a lossless multi-hop PVC writes no residual-error-rate sample at all",
          "[framerelay][review]") {
    // The other half of the refutation: the series is written only where a frame is destroyed -
    // ours in `FrSwitch::drop`, the reference's at its three `num_frames_destroyed` sites. On a
    // path with no loss NEITHER side writes anything, so the entry's "three-hop PVC with no loss"
    // cannot produce the four-to-one denominator it describes. Same topology, a trickle instead
    // of a burst.
    Net net;
    AccessConfig ca;
    ca.pvcs = {pvc(16, 1e9, 1e9, 0, 0, "A to B")};
    ca.default_rate_bps = kRateT1;
    AccessConfig cb;
    cb.pvcs = {pvc(200, 0, 0, 0, 0, "B to A")};
    cb.default_rate_bps = kRateT1;
    SwitchConfig c1;
    c1.port_count = 2;
    c1.port_rate_bps = {kRateT1, kRateT1};
    c1.buffer_capacity_bits = 80'000;
    c1.table = {{0, 16, 1, 100}, {1, 100, 0, 16}};
    SwitchConfig c2 = c1;
    c2.table = {{0, 100, 1, 200}, {1, 200, 0, 100}};
    const ObjId a = net.add_access("a", ca, 1, {SendSpec{0.0, 20, 0.01, 928, 0}}).fr;
    const ObjId b = net.add_access("b", cb, 1).fr;
    const ObjId s1 = net.add_switch("s1", c1);
    const ObjId s2 = net.add_switch("s2", c2);
    REQUIRE(net.link(a, 0, s1, 0, SimTime{}));
    REQUIRE(net.link(s1, 1, s2, 0, SimTime{}));
    REQUIRE(net.link(s2, 1, b, 0, SimTime{}));
    REQUIRE(net.run(sec(2.0)));

    const FrSwitch* sw1 = net.switch_process("s1");
    const FrSwitch* sw2 = net.switch_process("s2");
    REQUIRE(sw1 != nullptr);
    REQUIRE(sw2 != nullptr);
    CHECK(sw1->counters().frames_out == 20);
    CHECK(sw2->counters().frames_out == 20);
    CHECK(sw1->counters().dropped_total() == 0);
    CHECK(sw2->counters().dropped_total() == 0);
    CHECK(net.access("b").hooks->rx.size() == 20);
    CHECK(net.network().global_stat(stat_name::kResidualErrorRate).empty());
}

// ---- the delay-variance series divides by n ----------------------------------------------------

TEST_CASE("the PVC delay variance is the population variance, divided by n",
          "[framerelay][review]") {
    // `Frame Relay PVC.Delay Variance` and `Frame Relay.Delay Variance` are what the reference's
    // FRAD writes from `oms_stat_variance_obtain` (frms_frad_conn_v2.pr.c:2371-2373, :2381-2383),
    // and that function divides by `sample_count` on both terms, not by n-1. Measured inside a
    // reference run rather than read: fed 1..6 it returns 0, 0.25, 0.66666666666666696, 1.25, 2,
    // 2.9166666666666661, which is the population variance; the unbiased form would give 0.5, 1,
    // 1.667, 2.5, 3.5. See reference-findings U3.
    //
    // Three frames of different sizes, half a second apart so nothing queues behind anything, give
    // three distinct delays. The expected variance is computed from the delay series this run
    // writes, so the case is about the divisor and not about the delay arithmetic.
    Net net;
    AccessConfig ca;
    ca.pvcs = {pvc(16, 0, 0, 0, 0, "A to B")};
    ca.default_rate_bps = kRateT1;
    AccessConfig cb;
    cb.pvcs = {pvc(100, 0, 0, 0, 0, "B to A")};
    cb.default_rate_bps = kRateT1;
    SwitchConfig cs;
    cs.port_count = 2;
    cs.default_rate_bps = kRateT1;
    cs.table = {{0, 16, 1, 100}, {1, 100, 0, 16}};
    const ObjId a = net.add_access("a", ca, 1,
                                   {SendSpec{0.0, 1, 0, 928, 0}, SendSpec{0.5, 1, 0, 1928, 0},
                                    SendSpec{1.0, 1, 0, 2928, 0}},
                                   0, SimTime{})
                        .fr;
    const ObjId b = net.add_access("b", cb, 1).fr;
    const ObjId s = net.add_switch("s", cs);
    REQUIRE(net.link(a, 0, s, 0, SimTime{}));
    REQUIRE(net.link(s, 1, b, 0, SimTime{}));
    REQUIRE(net.run(sec(2.0)));

    const auto delay = net.stat(b, stat_name::kPvcDelay, 0);
    const auto var = net.stat(b, stat_name::kPvcDelayVariance, 0);
    REQUIRE(delay.size() == 3);
    REQUIRE(var.size() == 3);
    // Three distinct delays, or the case proves nothing.
    REQUIRE(delay[0].value < delay[1].value);
    REQUIRE(delay[1].value < delay[2].value);

    double sum = 0;
    for (std::size_t k = 0; k < 3; ++k) {
        sum += delay[k].value;
        const auto n = static_cast<double>(k + 1);
        const double mean = sum / n;
        double ss = 0;
        for (std::size_t j = 0; j <= k; ++j) ss += (delay[j].value - mean) * (delay[j].value - mean);
        const double population = ss / n;
        CHECK(var[k].value == Catch::Approx(population).epsilon(1e-12));
        // And what the unbiased convention would have written instead - a factor n/(n-1) larger,
        // which is 2x at the second sample and 1.5x at the third.
        if (k > 0) {
            const double unbiased = ss / (n - 1.0);
            CHECK(var[k].value < unbiased);
            CHECK(unbiased == Catch::Approx(var[k].value * n / (n - 1.0)).epsilon(1e-12));
        }
    }
    // The first sample is 0 either way: one sample has no spread, and the reference returns 0
    // there too (it computes sample_sq_sum/1 - average^2, which is exactly 0).
    CHECK(var[0].value == 0.0);

    // The network-wide series carries the same three values.
    const auto g = net.network().global_stat(stat_name::kDelayVariance);
    REQUIRE(g.size() == 3);
    for (std::size_t k = 0; k < 3; ++k) CHECK(g[k].value == var[k].value);
}

// A node failed while a frame is on its way in (finding K152): the frame is not accepted if the
// receiving node is disabled at any instant from its first bit to its last, on a point-to-point
// link (eth_pt_rx, as the reference's `dpt_ecc.ps.c:31-33`) and on a coax bus (the bus medium, as
// `dbu_ecc.ps.c:31-34`). The node's links stay up -- a `Node Only` failure -- so what is lost is
// lost at the receiver, not on the wire. The edges are a link's (K150): a failure covers
// [t_fail, t_recover), so a frame whose last bit arrives at the failure instant is lost and one
// whose first bit arrives at the recovery instant is delivered. The bit errors are drawn for a
// frame refused this way as for any other, so the frames after an outage meet the same errors as
// in a run without it. And the same run comes out at every partition and thread count.
#include <catch2/catch_test_macros.hpp>

#include <cstdint>
#include <format>
#include <string>
#include <utility>
#include <vector>

#include "netlab/ethernet/bus.hpp"
#include "netlab/ethernet/transceiver.hpp"
#include "test_helpers.hpp"

using namespace netlab;
using namespace netlab::ethernet;
using namespace netlab::ethernet::testing;

namespace {

struct Interval {
    SimTime start, end;
};

// The intervals in which a 0/1 statistic was 1: one per reception when receptions do not overlap.
std::vector<Interval> busy_intervals(const std::vector<process::Sample>& samples) {
    std::vector<Interval> out;
    bool on = false;
    SimTime from{};
    for (const auto& s : samples) {
        if (s.value == 1.0 && !on) {
            on = true;
            from = s.time;
        } else if (s.value == 0.0 && on) {
            on = false;
            out.push_back({from, s.time});
        }
    }
    return out;
}

SimTime mid(const Interval& i) { return SimTime::from_ps(i.start.ps() + (i.end.ps() - i.start.ps()) / 2); }

struct Outage {
    SimTime fail, recover;
};

// ---- point to point ---------------------------------------------------------------------------

struct PtpRun {
    std::vector<Interval> rx;         // B's receptions, from its receiver's busy statistic
    std::vector<SimTime> delivered;   // what reached B's higher layer, when
    std::size_t errors = 0;
};

// A sends one 1000-bit frame to B every `gap` from `gap` on, `count` of them, over a 100 Mbit/s
// link with a 10 us delay; B's node fails and recovers on `outages`. With `parts` > 1, B is in the
// second partition.
PtpRun run_ptp(const std::vector<Outage>& outages, int count, SimTime gap, double ber, std::uint32_t parts = 1,
               std::uint32_t threads = 1) {
    Scenario s(11, parts, threads);
    const StationNode a = add_test_station(s, "A", true, 1, 0);
    const StationNode b = add_test_station(s, "B", true, 2, parts > 1 ? 1 : 0);
    LinkSpec spec;
    spec.rate = kRate100M;
    spec.delay = us(10);
    spec.ber = ber;
    s.build->connect(a.port, b.port, spec);
    set_injector(s.n(), a.mac_if, 1000, 2);
    for (int k = 1; k <= count; ++k) inject(s.n(), a.mac_if, SimTime::from_ps(gap.ps() * k));
    for (const Outage& o : outages) {
        REQUIRE(s.n().fail(b.node, o.fail));
        REQUIRE(s.n().recover(b.node, o.recover));
    }
    REQUIRE(s.n().run_until(SimTime::from_ps(gap.ps() * (count + 2))));
    PtpRun r;
    r.rx = busy_intervals(stat(s.n(), b.port.rx, stat_name::kRxBusy));
    for (const auto& x : llc_of(s.n(), b.mac_if)->received()) r.delivered.push_back(x.time);
    r.errors = s.n().errors().size();
    return r;
}

// The delivery times of `base`'s frames whose index is in `keep`, given that frame k of the
// baseline was delivered at base.delivered[k] (a baseline with no errors delivers every frame).
std::vector<SimTime> pick(const std::vector<SimTime>& all, const std::vector<int>& keep) {
    std::vector<SimTime> out;
    for (int k : keep) out.push_back(all[static_cast<std::size_t>(k)]);
    return out;
}

// ---- bus --------------------------------------------------------------------------------------

struct BusRun {
    std::vector<Interval> at_tap2;    // the carrier at S2's tap
    std::vector<SimTime> s1, s2;      // what reached S1's and S2's higher layers, when
    std::size_t errors = 0;
};

// Three coax stations 1 us apart; S0 broadcasts one 1000-bit frame every 10 ms, `count` of them,
// and S2's node fails and recovers on `outages`.
BusRun run_bus(const std::vector<Outage>& outages, int count) {
    Scenario s(3);
    const BusNode bus = s.build->add_bus("coax", 3, kRate10M);
    std::vector<CoaxStation> st;
    for (int i = 0; i < 3; ++i) {
        s.build->set_tap_offset(bus, i, us(i));
        st.push_back(add_test_coax_station(s, std::format("S{}", i), bus, i));
    }
    set_injector(s.n(), st[0].mac_if, 1000, kBroadcastAddr);
    const SimTime gap = SimTime::from_seconds(0.01);
    for (int k = 1; k <= count; ++k) inject(s.n(), st[0].mac_if, SimTime::from_ps(gap.ps() * k));
    for (const Outage& o : outages) {
        REQUIRE(s.n().fail(st[2].node, o.fail));
        REQUIRE(s.n().recover(st[2].node, o.recover));
    }
    REQUIRE(s.n().run_until(SimTime::from_ps(gap.ps() * (count + 2))));
    BusRun r;
    r.at_tap2 = busy_intervals(stat(s.n(), bus.medium, std::format("{} {}", stat_name::kBusBusy, 2)));
    for (const auto& x : llc_of(s.n(), st[1].mac_if)->received()) r.s1.push_back(x.time);
    for (const auto& x : llc_of(s.n(), st[2].mac_if)->received()) r.s2.push_back(x.time);
    r.errors = s.n().errors().size();
    return r;
}

}  // namespace

TEST_CASE("K152 a point-to-point frame received while its node is disabled is not accepted, at every edge",
          "[k152][node-failure]") {
    const SimTime gap = SimTime::from_seconds(0.01);
    const PtpRun base = run_ptp({}, 10, gap, 0.0);
    REQUIRE(base.errors == 0);
    REQUIRE(base.rx.size() == 10);
    REQUIRE(base.delivered.size() == 10);
    // Two outages placed on the baseline's own reception intervals at B:
    //   the first fails at frame 2's LAST bit (lost: it ends at the failure instant), takes frame 3
    //   whole, and recovers in the middle of frame 4 (lost: down for part of it);
    //   the second fails in the middle of frame 6 (lost) and recovers at frame 8's FIRST bit
    //   (delivered: up from that instant), taking frame 7 whole.
    const std::vector<Outage> outages = {{base.rx[2].end, mid(base.rx[4])}, {mid(base.rx[6]), base.rx[8].start}};
    const PtpRun r = run_ptp(outages, 10, gap, 0.0);
    CHECK(r.errors == 0);
    // B's receiver still times every reception -- the link is up, the frames arrive -- ...
    REQUIRE(r.rx.size() == 10);
    for (std::size_t k = 0; k < 10; ++k) {
        CHECK(r.rx[k].start == base.rx[k].start);
        CHECK(r.rx[k].end == base.rx[k].end);
    }
    // ... and accepts only those that found the node enabled from the first bit to the last.
    CHECK(r.delivered == pick(base.delivered, {0, 1, 5, 8, 9}));
}

TEST_CASE("K152 a frame refused for its node's outage still draws its bit errors", "[k152][node-failure]") {
    // With bit errors, a frame is refused either for its errors or for the outage; the outage must
    // not consume or skip a draw, or every frame after it would meet other errors than in the run
    // without the outage. The outage takes frames 10 to 14 whole.
    const SimTime gap = SimTime::from_seconds(0.002);
    const int n = 40;
    const double ber = 3e-4;
    const PtpRun base = run_ptp({}, n, gap, ber);
    REQUIRE(base.errors == 0);
    REQUIRE(base.rx.size() == static_cast<std::size_t>(n));
    const std::vector<Outage> outages = {{base.rx[10].start, base.rx[15].start}};
    const PtpRun r = run_ptp(outages, n, gap, ber);
    REQUIRE(r.errors == 0);
    // Frame k is delivered, if at all, between its own first bit and the next frame's (the frames
    // are 2 ms apart and last about 11 us), so the outage's frames are those delivered in
    // [rx[10].start, rx[15].start).
    const auto in_outage = [&base](SimTime t) { return t >= base.rx[10].start && t < base.rx[15].start; };
    std::size_t after = 0;
    for (SimTime t : base.delivered) after += t >= base.rx[15].start ? 1 : 0;
    INFO("baseline delivered " << base.delivered.size() << " of " << n << ", " << after << " of the last 25");
    // The case means something only if errors refuse some frames after the outage.
    REQUIRE(after < 25);
    REQUIRE(after > 0);
    std::vector<SimTime> expect;
    for (SimTime t : base.delivered)
        if (!in_outage(t)) expect.push_back(t);
    REQUIRE(expect.size() < base.delivered.size());  // the outage took at least one good frame
    CHECK(r.delivered == expect);
}

TEST_CASE("K152 a coax frame is not delivered to a tap whose node is disabled during its reception there",
          "[k152][node-failure][bus]") {
    const BusRun base = run_bus({}, 10);
    REQUIRE(base.errors == 0);
    REQUIRE(base.at_tap2.size() == 10);
    REQUIRE(base.s1.size() == 10);
    REQUIRE(base.s2.size() == 10);
    // The point-to-point case's two outages, on the carrier at S2's tap.
    const std::vector<Outage> outages = {{base.at_tap2[2].end, mid(base.at_tap2[4])},
                                         {mid(base.at_tap2[6]), base.at_tap2[8].start}};
    const BusRun r = run_bus(outages, 10);
    CHECK(r.errors == 0);
    // The carrier at the failed node's tap is as before (dbu_coll does not read the flag), S1 takes
    // every frame, and S2 only those whose reception found its node enabled throughout.
    REQUIRE(r.at_tap2.size() == 10);
    for (std::size_t k = 0; k < 10; ++k) CHECK(r.at_tap2[k].start == base.at_tap2[k].start);
    CHECK(r.s1 == base.s1);
    CHECK(r.s2 == pick(base.s2, {0, 1, 5, 8, 9}));
}

TEST_CASE("K152 a node's outage gives the same run at every partition and thread count",
          "[k152][node-failure][determinism]") {
    const SimTime gap = SimTime::from_seconds(0.002);
    const PtpRun probe = run_ptp({}, 30, gap, 3e-4);
    REQUIRE(probe.rx.size() == 30);
    const std::vector<Outage> outages = {{mid(probe.rx[5]), probe.rx[9].start}, {probe.rx[17].end, mid(probe.rx[22])}};
    const PtpRun base = run_ptp(outages, 30, gap, 3e-4);
    REQUIRE(base.errors == 0);
    REQUIRE(base.delivered.size() < probe.delivered.size());
    for (auto [parts, threads] : {std::pair{2u, 1u}, std::pair{2u, 2u}, std::pair{2u, 4u}}) {
        INFO("partitions " << parts << " threads " << threads);
        const PtpRun r = run_ptp(outages, 30, gap, 3e-4, parts, threads);
        CHECK(r.errors == 0);
        CHECK(r.delivered == base.delivered);
        REQUIRE(r.rx.size() == base.rx.size());
        for (std::size_t k = 0; k < r.rx.size(); ++k) {
            CHECK(r.rx[k].start == base.rx[k].start);
            CHECK(r.rx[k].end == base.rx[k].end);
        }
    }
}

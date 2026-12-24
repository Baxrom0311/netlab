// A whole ATM scenario through the process models: a source, AAL5 segmentation, one or more
// switches, reassembly and a sink. Then the two claims that matter most: CBR is protected from
// UBR in a real run, and the results do not depend on the partitioning or the thread count.
#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include "atmnet.hpp"

using namespace netlab;
using namespace netlab::atm;
using namespace netlab::atm::testing;
using Catch::Matchers::WithinAbs;

namespace {

std::vector<double> values(const std::vector<process::Sample>& s) {
    std::vector<double> v;
    v.reserve(s.size());
    for (const process::Sample& x : s) v.push_back(x.value);
    return v;
}

// The population variance of the samples, which is what every reference statistic whose name
// ends in "Delay Variation" carries.
double variance(const std::vector<double>& v) {
    if (v.empty()) return 0;
    double m = 0;
    for (double x : v) m += x;
    m /= static_cast<double>(v.size());
    double ss = 0;
    for (double x : v) ss += (x - m) * (x - m);
    return ss / static_cast<double>(v.size());
}

double stdev(const std::vector<double>& v) {
    if (v.size() < 2) return 0;
    return std::sqrt(variance(v));
}

double spread(const std::vector<double>& v) {
    if (v.empty()) return 0;
    return *std::max_element(v.begin(), v.end()) - *std::min_element(v.begin(), v.end());
}

}  // namespace

TEST_CASE("an SDU crosses one switch and arrives whole") {
    // The source stops well before the horizon, so every cell it produced has drained and the
    // counts can be compared exactly rather than approximately.
    ScenarioConfig cfg;
    cfg.horizon = 1.5;
    cfg.switches = 1;
    Flow f;
    f.name = "single";
    f.interarrival = 0.01;  // 100 SDUs/s
    f.sdu_bits = 4096;      // 512 octets -> 520 with the trailer -> 528 -> 11 cells
    f.start = 0.0;
    f.stop = 1.005;
    cfg.flows = {f};

    const ScenarioResult r = run_scenario(cfg);
    REQUIRE(r.errors == 0);
    REQUIRE(r.flows.size() == 1);
    const FlowResult& fl = r.flows.front();

    const Aal5Sizing z = aal5_sizing(512);
    CHECK(z.cells == 11);
    CHECK(z.pdu_octets == 528);

    CHECK(fl.sdus_sent == 101);  // t = 0, 0.01, ..., 1.00 inclusive
    CHECK(fl.sdus_delivered == fl.sdus_sent);
    CHECK(fl.cells_sent == fl.sdus_sent * z.cells);
    CHECK(fl.cells_received == fl.cells_sent);
    CHECK(fl.reassembly_errors == 0);

    // The switch saw every cell on its ingress port and sent every one on the egress port.
    REQUIRE(r.switch_ports.size() == 1);
    REQUIRE(r.switch_ports[0].size() == 2);
    CHECK(r.switch_ports[0][0].cells_rcvd == fl.cells_sent);
    CHECK(r.switch_ports[0][0].bits_rcvd == fl.cells_sent * kCellBits);
    CHECK(r.switch_ports[0][1].cells_sent == fl.cells_sent);
    CHECK(r.switch_ports[0][1].bits_sent == fl.cells_sent * kCellBits);
    CHECK(r.switch_ports[0][0].cells_dropped == 0);
    CHECK(r.switch_ports[0][1].cells_dropped == 0);
    CHECK(r.switch_ports[0][0].unknown_vc == 0);
    CHECK(r.switch_backlog.at(0) == 0);
    // Nothing was lost, so every class's cell loss ratio is zero.
    for (double c : r.clr) CHECK(c == 0.0);
    // The default category is UBR, so that is the only class with delay samples.
    CHECK(r.class_cell_delay[4].size() == fl.cells_received);
    CHECK(r.class_cell_delay[0].empty());
}

TEST_CASE("the cell delay over a three-switch PVC is the serialisation and propagation it should be") {
    ScenarioConfig cfg;
    cfg.horizon = 0.6;
    cfg.switches = 3;
    cfg.link_delay = SimTime::from_us(100);
    Flow f;
    f.name = "chain";
    f.interarrival = 0.01;
    f.sdu_bits = 376;  // 47 octets -> 55 data octets -> 96 -> 2 cells
    f.stop = 0.505;
    cfg.flows = {f};

    const ScenarioResult r = run_scenario(cfg);
    REQUIRE(r.errors == 0);
    const FlowResult& fl = r.flows.front();
    CHECK(aal5_sizing(47).cells == 2);
    CHECK(fl.sdus_sent == 51);
    CHECK(fl.cells_sent == fl.sdus_sent * 2);
    CHECK(fl.sdus_delivered == fl.sdus_sent);
    CHECK(fl.reassembly_errors == 0);

    // Four links of 100 us plus four cell serialisations at OC-3 (2.726 us each), the host's port
    // and one per switch, are the floor. On top of it each switch charges its 1e-10 s VC lookup
    // and holds the cell for its port's next cell slot (finding K94), and the second cell of a
    // PDU leaves each switch one cell time after the first. Every cell's delay is what that grid
    // gives these cells, smallest 412.706 us and largest 418.107 us; until 2026-12-23, without
    // the grid, they were the floor itself and the floor plus one cell time.
    const double tx = static_cast<double>(kCellBits) / kRateOc3;
    const double floor_delay = 4 * 100e-6 + 4 * tx;
    const std::vector<double> cd = values(fl.cell_delays);
    REQUIRE(cd.size() == fl.cells_sent);
    const std::vector<double> want = slotted_chain_delays(3, SimTime::from_us(100), SimTime::from_seconds(1e-10), SimTime::from_ms(10), 51, 2);
    REQUIRE(want.size() == cd.size());
    for (std::size_t i = 0; i < cd.size(); ++i) CHECK_THAT(cd[i], WithinAbs(want[i], 5e-9));
    const double smallest = *std::min_element(cd.begin(), cd.end());
    const double largest = *std::max_element(cd.begin(), cd.end());
    INFO("floor " << floor_delay << " smallest " << smallest << " largest " << largest);
    CHECK(smallest > floor_delay);
    CHECK_THAT(smallest, WithinAbs(412.705761e-6, 1e-12));
    CHECK_THAT(largest, WithinAbs(418.106996e-6, 1e-12));
}

TEST_CASE("CBR is protected from UBR when the switch port is the bottleneck") {
    // One CBR flow and one greedy UBR flow meet on the same egress port, and the port is much
    // slower than the two sources together, so the queue fills and cells are really lost.
    ScenarioConfig cfg;
    cfg.horizon = 1.0;
    cfg.switches = 1;
    cfg.link_rate = kRateOc3;
    cfg.switch_rate = 4.0e6;  // 9433.96 cells/s on the egress port
    cfg.switch_buffer_cells = 2000;
    cfg.thresholds.efci = 1.0;
    cfg.thresholds.clp0_epd = 1.1;
    cfg.thresholds.clp1_epd = 1.1;
    cfg.thresholds.clp0_ppd = 1.1;
    cfg.thresholds.clp1_ppd = 1.1;

    Flow cbr;
    cbr.name = "cbr";
    cbr.category = ServiceCategory::Cbr;
    cbr.interarrival = 0.002;  // 500 SDUs/s
    cbr.sdu_bits = 376;        // 2 cells each -> 1000 cells/s
    cbr.vpi = 1;
    cbr.vci = 40;
    cbr.stop = 0.9;
    Flow ubr;
    ubr.name = "ubr";
    ubr.category = ServiceCategory::Ubr;
    ubr.interarrival = 0.0005;  // 2000 SDUs/s
    ubr.sdu_bits = 3000;        // 375 octets -> 383 -> 384 -> 8 cells -> 16000 cells/s offered
    ubr.vpi = 2;
    ubr.vci = 50;
    ubr.stop = 0.9;
    cfg.flows = {cbr, ubr};

    const ScenarioResult r = run_scenario(cfg);
    REQUIRE(r.errors == 0);
    REQUIRE(r.flows.size() == 2);
    const FlowResult& cbr_r = r.flows[0];
    const FlowResult& ubr_r = r.flows[1];

    // The egress port is port 2 of the switch (ports 0 and 1 face the two sources).
    REQUIRE(r.switch_ports[0].size() == 3);
    const AtmSwitch::PortCounters& egress = r.switch_ports[0][2];
    CHECK(egress.cells_dropped > 0);  // the port really was the bottleneck
    // Every cell the switch received was forwarded, dropped, or is still queued.
    CHECK(egress.cells_rcvd == 0);
    const std::uint64_t in = r.switch_ports[0][0].cells_rcvd + r.switch_ports[0][1].cells_rcvd;
    CHECK(in == egress.cells_sent + egress.cells_dropped + r.switch_backlog.at(0));
    CHECK(r.switch_ports[0][0].cells_dropped == 0);
    CHECK(r.switch_ports[0][1].cells_dropped == 0);

    // The CBR class lost nothing; the UBR class absorbed the whole shortfall. Under the
    // reference's default, Round Robin, that is still true for a CBR flow whose offered rate is
    // well under the port's share of a turn: 1000 cells/s against 9434, so CBR gets a turn
    // whenever it has a cell and never queues more than its own PDU.
    CHECK(r.clr[static_cast<std::size_t>(ServiceCategory::Cbr)] == 0.0);
    CHECK(r.clr[static_cast<std::size_t>(ServiceCategory::Ubr)] > 0.3);

    // The CBR flow's cell delay stays at the floor while the UBR flow's grows until the buffer
    // is full, because the backlog in front of a UBR cell is the whole queue.
    const std::vector<double> cbr_cd = values(r.class_cell_delay[static_cast<std::size_t>(ServiceCategory::Cbr)]);
    const std::vector<double> ubr_cd = values(r.class_cell_delay[static_cast<std::size_t>(ServiceCategory::Ubr)]);
    REQUIRE(cbr_cd.size() > 800);
    REQUIRE(ubr_cd.size() > 5000);
    const double tx_fast = static_cast<double>(kCellBits) / kRateOc3;
    const double tx_slow = static_cast<double>(kCellBits) / cfg.switch_rate;
    const double floor_delay = 2 * cfg.link_delay.seconds() + tx_fast + tx_slow;
    const double worst_cbr = *std::max_element(cbr_cd.begin(), cbr_cd.end());
    const double worst_ubr = *std::max_element(ubr_cd.begin(), ubr_cd.end());
    INFO("CBR worst " << worst_cbr << " floor " << floor_delay << " one slow slot " << tx_slow
                      << "; CBR spread " << spread(cbr_cd) << " UBR spread " << spread(ubr_cd)
                      << " UBR worst " << worst_ubr);
    // **Rewritten for finding A1.** This case used to assert `floor + 2 * tx_slow`, which is the
    // bound of the strict category priority this port used to apply unconditionally, and it
    // therefore asserted the defect. Under the reference's default the categories take turns, so
    // the second cell of a CBR PDU waits for three slow slots and not two: the cell already in
    // the server, the UBR cell that takes the turn between the PDU's two cells, and the PDU's
    // own first cell. Derived, not fitted -- and it is an equality, not just a ceiling.
    // **Re-derived 2026-12-23 for finding K94.** The port takes a cell at each of its 106 us
    // slots, which the UBR backlog keeps busy, and a cell joins the queue after the 1e-10 s VC
    // lookup. So the three slots are counted from the last slot boundary before the PDU's first
    // cell joined, and the worst PDU is the one whose first cell joined closest after a boundary:
    // `eps` below, 0.7264 us. RR 626.000 us and PQ 520.000 us, where they were 626.726 us and
    // 520.726 us when a cell went out the moment the port was free.
    const double lookup = 1e-10;
    double eps = tx_slow;
    for (std::uint64_t k = 0; k < cbr_r.sdus_sent; ++k) {
        eps = std::min(eps, std::fmod(static_cast<double>(k) * cbr.interarrival + tx_fast + cfg.link_delay.seconds() + lookup,
                                      tx_slow));
    }
    INFO("closest after a slot boundary " << eps);
    CHECK(worst_cbr <= floor_delay + 3 * tx_slow + 1e-9);
    CHECK_THAT(worst_cbr, WithinAbs(floor_delay + lookup + 3 * tx_slow - eps, 5e-9));
    // The UBR flow, by contrast, ends up waiting behind a nearly full buffer.
    CHECK(worst_ubr > 0.9 * cfg.switch_buffer_cells * tx_slow);
    CHECK(worst_ubr > 100 * worst_cbr);
    // And the delay variation follows: CBR is steady, UBR is not.
    CHECK(stdev(cbr_cd) < 2 * tx_slow);
    CHECK(stdev(ubr_cd) > 50 * stdev(cbr_cd));

    // Both sources offered what they were asked to, counted in whole PDUs.
    CHECK(cbr_r.cells_sent == cbr_r.sdus_sent * 2);
    CHECK(ubr_r.cells_sent == ubr_r.sdus_sent * 8);

    // A1: the strict order is still available, as the reference's `Priority Queuing`, and it is
    // what buys back the two-slot bound. Same scenario, same seed, scheme changed and CBR given
    // the highest class weight.
    ScenarioConfig pq = cfg;
    pq.scheme = ServiceScheme::PriorityQueuing;
    pq.class_weights = {{5, 4, 3, 2, 1}};
    const ScenarioResult p = run_scenario(pq);
    REQUIRE(p.errors == 0);
    const std::vector<double> pq_cbr = values(p.class_cell_delay[static_cast<std::size_t>(ServiceCategory::Cbr)]);
    REQUIRE(pq_cbr.size() > 800);
    const double pq_worst = *std::max_element(pq_cbr.begin(), pq_cbr.end());
    INFO("PQ CBR worst " << pq_worst << " RR CBR worst " << worst_cbr);
    CHECK_THAT(pq_worst, WithinAbs(floor_delay + lookup + 2 * tx_slow - eps, 5e-9));
    CHECK(pq_worst < worst_cbr);
    CHECK(p.clr[static_cast<std::size_t>(ServiceCategory::Cbr)] == 0.0);
}

TEST_CASE("the per-class cell delay variation statistic is the running variance of the class") {
    // The reference writes a delay and a delay-variation sample for every cell, and the
    // variation value is the VARIANCE of the delay samples so far - its own helper computes
    // sum(x^2)/n - mean^2 and nothing takes a square root of it, which is also why the name
    // carries no unit while every delay name ends in "(sec)". Check ours is the same quantity,
    // and that it is NOT the deviation: the two differ by orders of magnitude at these delays,
    // so a reader comparing the series against the reference would be badly wrong either way.
    ScenarioConfig cfg;
    cfg.horizon = 0.3;
    cfg.switches = 2;
    Flow f;
    f.name = "v";
    f.interarrival = 0.005;
    f.sdu_bits = 1024;
    f.stop = 0.25;
    cfg.flows = {f};
    const ScenarioResult r = run_scenario(cfg);
    REQUIRE(r.errors == 0);

    const std::size_t ubr = static_cast<std::size_t>(ServiceCategory::Ubr);
    const std::vector<double> d = values(r.class_cell_delay[ubr]);
    const std::vector<double> v = values(r.class_cell_cdv[ubr]);
    REQUIRE(d.size() > 100);
    REQUIRE(v.size() == d.size());
    // Recompute the variance over the whole series and compare with the last sample written.
    CHECK_THAT(v.back(), WithinAbs(variance(d), 1e-20));
    CHECK(v.front() == 0.0);  // one sample has no spread
    // The distinction is not academic at these magnitudes.
    const double sd = stdev(d);
    REQUIRE(sd > 1e-9);
    CHECK(v.back() < sd / 100.0);

    // The same series is written to the global statistic of the same name, because the
    // reference registers each ATM-group statistic both local and global (atm.md 9.1).
    const std::vector<double> gd = values(r.global_cell_delay);
    const std::vector<double> gv = values(r.global_cell_cdv);
    REQUIRE(gd.size() == d.size());
    REQUIRE(gv.size() == v.size());
    CHECK(gv.back() == v.back());
    CHECK(!r.global_aal5_delay.empty());
    CHECK(!r.global_aal5_dv.empty());
    CHECK_THAT(values(r.global_aal5_dv).back(), WithinAbs(variance(values(r.global_aal5_delay)), 1e-20));
}

TEST_CASE("a switch charges its VP/VC lookup delay to every cell it forwards") {
    // The reference hands a forwarded cell on with exactly the configured lookup delay
    // (atm.md fact F16), so the delay has to show up in the cell transfer delay of a real run.
    // Two runs of the same scenario, one with a lookup delay and one without: the difference
    // must be the delay, once per switch, and nothing else.
    ScenarioConfig base;
    base.horizon = 0.3;
    base.switches = 3;
    Flow f;
    f.name = "l";
    f.interarrival = 0.01;
    f.sdu_bits = 320;  // 40 octets -> one cell, so no cell ever waits behind its own PDU
    f.stop = 0.2;
    base.flows = {f};

    ScenarioConfig slow = base;
    slow.delays.vc_lookup = SimTime::from_us(6);
    slow.delays.vp_lookup = SimTime::from_us(2);

    const ScenarioResult fast_r = run_scenario(base);
    const ScenarioResult slow_r = run_scenario(slow);
    REQUIRE(fast_r.errors == 0);
    REQUIRE(slow_r.errors == 0);
    const std::vector<double> fast_d = values(fast_r.flows.front().cell_delays);
    const std::vector<double> slow_d = values(slow_r.flows.front().cell_delays);
    REQUIRE(fast_d.size() > 10);
    REQUIRE(slow_d.size() == fast_d.size());
    // Every hop is VC-switched here, and there are three of them. The base run has the
    // reference's 1e-10 s VC lookup, and either way a cell then waits for its port's next cell
    // slot (finding K94): every cell's delay is what the slot grid gives it. The smallest moves
    // by 16.770 us, where it moved by exactly 3 x 6 us before 2026-12-23.
    const int n = static_cast<int>(fast_d.size());
    const std::vector<double> want_fast = slotted_chain_delays(3, SimTime::from_us(100), SimTime::from_seconds(1e-10), SimTime::from_ms(10), n, 1);
    const std::vector<double> want_slow = slotted_chain_delays(3, SimTime::from_us(100), SimTime::from_us(6), SimTime::from_ms(10), n, 1);
    for (int i = 0; i < n; ++i) {
        CHECK_THAT(fast_d[static_cast<std::size_t>(i)], WithinAbs(want_fast[static_cast<std::size_t>(i)], 5e-9));
        CHECK_THAT(slow_d[static_cast<std::size_t>(i)], WithinAbs(want_slow[static_cast<std::size_t>(i)], 5e-9));
    }
    const double fast_min = *std::min_element(fast_d.begin(), fast_d.end());
    const double slow_min = *std::min_element(slow_d.begin(), slow_d.end());
    INFO("floor without lookup " << fast_min << " with lookup " << slow_min);
    CHECK_THAT(slow_min - fast_min, WithinAbs(16.769547e-6, 1e-12));
    // And no cell is left behind in the switch when the run ends.
    for (std::uint32_t b : slow_r.switch_backlog) CHECK(b == 0);
    CHECK(slow_r.flows.front().sdus_delivered == slow_r.flows.front().sdus_sent);
}

TEST_CASE("a lookup delay does not disturb determinism over partitions and threads") {
    ScenarioConfig base;
    base.horizon = 0.3;
    base.switches = 3;
    base.delays.vc_lookup = SimTime::from_us(6);
    Flow a;
    a.name = "a";
    a.category = ServiceCategory::Cbr;
    a.interarrival = 0.001;
    a.sdu_bits = 800;
    Flow b;
    b.name = "b";
    b.vpi = 7;
    b.vci = 200;
    b.interarrival = 0.0004;
    b.sdu_bits = 3200;
    base.flows = {a, b};

    std::string want;
    for (std::uint32_t parts : {1u, 2u, 4u}) {
        for (std::uint32_t threads : {1u, 4u}) {
            ScenarioConfig cfg = base;
            cfg.partitions = parts;
            cfg.threads = threads;
            const ScenarioResult r = run_scenario(cfg);
            REQUIRE(r.errors == 0);
            const std::string got = r.signature();
            REQUIRE(got.size() > 1000);
            if (want.empty()) {
                want = got;
            } else {
                INFO("partitions " << parts << " threads " << threads);
                CHECK(got == want);
            }
        }
    }
}

TEST_CASE("the same scenario is bit-identical under 1, 2 and 4 partitions and 1 and 4 threads") {
    ScenarioConfig base;
    base.horizon = 0.4;
    base.switches = 3;
    base.switch_rate = 8.0e6;  // loaded enough that queues form and cells are lost
    base.switch_buffer_cells = 400;
    // Finding A6: the sources must be UNPACED for this scenario's preconditions to hold. With the
    // SAR paced by each connection's own PCR -- the reference's default -- a source cannot violate
    // its own traffic contract at all, so the network-side policer never discards and the switch
    // queues never fill. `Segmentation Rate` is the reference's own knob for taking the SAR's rate
    // limit off (`ams_aal_disp_v3.pr.c:484`, `ams_aal5_conn_v3.pr.c:687`), and a scenario that
    // wants to exercise UPC is exactly what it is for.
    base.segmentation_rate = 1.0e12;
    Flow a;
    a.name = "a";
    a.category = ServiceCategory::Cbr;
    a.interarrival = 0.002;
    a.sdu_bits = 376;
    a.vpi = 1;
    a.vci = 40;
    // 1000 cells/s offered against a 400 cell/s contract and almost no tolerance: the CBR
    // scheme's single bucket discards, which is the other half of the policer's behaviour.
    a.contract.pcr = 400;
    a.contract.pcr0 = 400;
    a.contract.cdvt = 0.0001;
    Flow b;
    b.name = "b";
    b.category = ServiceCategory::Ubr;
    b.interarrival = 0.0005;
    b.sdu_bits = 3000;
    b.vpi = 2;
    b.vci = 50;
    Flow c;
    c.name = "c";
    c.category = ServiceCategory::NrtVbr;
    c.interarrival = 0.001;
    c.sdu_bits = 1024;
    c.vpi = 3;
    c.vci = 60;
    c.contract.pcr = 5000;
    c.contract.pcr0 = 5000;
    c.contract.scr = 500;
    c.contract.scr0 = 500;
    c.contract.mbs = 10;
    c.contract.mbs0 = 10;
    c.contract.cdvt = 0.001;
    base.flows = {a, b, c};

    base.seed = 7;
    base.partitions = 1;
    base.threads = 1;
    const ScenarioResult ref = run_scenario(base);
    REQUIRE(ref.errors == 0);
    const std::string want = ref.signature();

    // The run has to be doing something, or the claim is empty: cells on three classes, cells
    // lost in a switch queue, cells discarded by a policer and cells tagged by another.
    REQUIRE(want.size() > 100000);
    REQUIRE(ref.flows.front().sdus_delivered > 50);
    std::uint64_t dropped = 0, discards = 0, tags = 0;
    for (const auto& ports : ref.switch_ports) {
        for (const auto& p : ports) {
            dropped += p.cells_dropped;
            discards += p.upc_discards;
            tags += p.upc_tags;
        }
    }
    INFO("reference run: " << dropped << " cells dropped, " << discards << " discarded and " << tags
                           << " tagged by a policer");
    REQUIRE(dropped > 0);
    REQUIRE(discards > 0);
    REQUIRE(tags > 0);
    for (std::size_t cat : {std::size_t{0}, std::size_t{2}, std::size_t{4}})
        REQUIRE(ref.class_cell_delay[cat].size() > 10);

    for (std::uint32_t parts : {1u, 2u, 4u}) {
        for (std::uint32_t threads : {1u, 4u}) {
            ScenarioConfig cfg = base;
            cfg.partitions = parts;
            cfg.threads = threads;
            const ScenarioResult got = run_scenario(cfg);
            INFO("partitions " << parts << " threads " << threads);
            CHECK(got.errors == 0);
            CHECK(got.signature() == want);
        }
    }
}

TEST_CASE("a different seed changes nothing, because nothing in the ATM module is random") {
    // Worth pinning: the ATM module makes no random draws at all. A statistic that moved with
    // the seed would mean a hidden source of randomness, which is exactly what a determinism
    // claim has to rule out.
    ScenarioConfig cfg;
    cfg.horizon = 0.3;
    cfg.seed = 1;
    const std::string a = run_scenario(cfg).signature();
    cfg.seed = 999;
    const std::string b = run_scenario(cfg).signature();
    CHECK(a == b);
    CHECK(a.size() > 1000);
}

// ---- finding A6: the SAR paces cells at 1/PCR --------------------------------------------------

namespace {

// One CBR flow from one host, across one switch, for one second, offering `cells_per_s` cells a
// second on a connection whose contract declares `pcr`.
ScenarioConfig paced_flow(double pcr, double seg_rate) {
    ScenarioConfig cfg;
    cfg.horizon = 1.0;
    cfg.switches = 1;
    cfg.link_rate = kRateOc3;
    cfg.switch_rate = kRateOc3;
    cfg.switch_buffer_cells = 20000;
    cfg.thresholds.efci = 1.0;
    cfg.thresholds.clp0_epd = 1.1;
    cfg.thresholds.clp1_epd = 1.1;
    cfg.thresholds.clp0_ppd = 1.1;
    cfg.thresholds.clp1_ppd = 1.1;
    cfg.segmentation_rate = seg_rate;
    Flow f;
    f.name = "cbr";
    f.category = ServiceCategory::Cbr;
    f.interarrival = 0.001;  // 1000 SDUs/s
    f.sdu_bits = 376;        // 2 cells each -> 2000 cells/s offered
    f.vpi = 1;
    f.vci = 40;
    f.stop = 1.0;
    f.contract.pcr = pcr;
    f.contract.pcr0 = pcr;
    // Tolerance enough that the host's own pacing is never read as a violation by the switch.
    f.contract.cdvt = 1.0;
    cfg.flows = {f};
    return cfg;
}

}  // namespace

TEST_CASE("A6 the SAR releases one cell every 1/PCR seconds, not the whole PDU at line rate") {
    // 2000 cells/s offered on a connection whose contract declares a PCR of 500 cells/s. The
    // reference's AAL releases one segment every 1/PCR seconds and carries `segmentation_time`
    // across PDU boundaries, so what reaches the line is 500 cells a second and the rest waits
    // inside the AAL.
    const ScenarioResult r = run_scenario(paced_flow(500.0, 0.0));
    REQUIRE(r.errors == 0);
    REQUIRE(r.flows.size() == 1);
    const FlowResult& f = r.flows.front();
    // 1000 SDUs were offered, so 2000 cells; one second at 500 cells/s releases 500 of them, and
    // the first is released one whole interval in rather than at t = 0, so 499 can have reached
    // the line by the end of the run with one still being clocked out.
    CHECK(f.sdus_sent == 1000);
    CHECK(f.cells_sent >= 499);
    CHECK(f.cells_sent <= 500);

    // Unpaced, the same offered load reaches the line in full: the port serialiser at OC-3 clocks
    // a cell in 2.73 us and 2000 cells need 5.5 ms of a 1 s run.
    const ScenarioResult u = run_scenario(paced_flow(500.0, 1.0e12));
    REQUIRE(u.errors == 0);
    CHECK(u.flows.front().sdus_sent == 1000);
    CHECK(u.flows.front().cells_sent == 2000);
    CHECK(u.flows.front().cells_sent > 3 * f.cells_sent);
}

TEST_CASE("A6 Segmentation Rate overrides the connection's PCR, and no PCR means no pacing") {
    // `seg_rate > 0` wins over the contract (`ams_aal5_conn_v3.pr.c:687`, `:718`): a PCR of 500
    // with a Segmentation Rate of 1000 releases 1000 cells in the second, not 500.
    const ScenarioResult over = run_scenario(paced_flow(500.0, 1000.0));
    REQUIRE(over.errors == 0);
    CHECK(over.flows.front().cells_sent >= 999);
    CHECK(over.flows.front().cells_sent <= 1000);

    // A connection that declares no PCR at all is not paced. This is the one deliberate deviation
    // from the reference, which floors a non-positive PCR at 100 segments/s -- a state it can only
    // reach with a contract whose PCR is unset, because a missing contract is fatal there
    // (`:675-679`). See sim/docs/atm.md section 8.2.
    const ScenarioResult none = run_scenario(paced_flow(0.0, 0.0));
    REQUIRE(none.errors == 0);
    CHECK(none.flows.front().cells_sent == 2000);
}

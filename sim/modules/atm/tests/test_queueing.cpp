// Per-VC queueing: the service order between categories, round-robin inside one, the discard
// thresholds and EFCI marking - all on the queue set alone, with no kernel in the way.
#include <algorithm>
#include <array>
#include <string>
#include <vector>

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include "atmfix.hpp"
#include "netlab/atm/queueing.hpp"

using namespace netlab;
using namespace netlab::atm;
using netlab::atm::test::Fixture;
using Catch::Matchers::WithinAbs;
using Catch::Matchers::WithinRel;

namespace {

struct QFix : Fixture {
    packet::Packet cell(std::uint32_t vpi, std::uint32_t vci, std::uint32_t pt = kPtUserData,
                        Clp clp = Clp::High) {
        CellHeader h;
        h.vpi = vpi;
        h.vci = vci;
        h.pt = pt;
        h.clp = clp;
        return make_cell(ids, now, cell_fmt(), h, {});
    }
};

}  // namespace

TEST_CASE("a cell is charged 53 octets in the queue's occupancy") {
    QFix f;
    PortQueueConfig cfg;
    cfg.capacity_cells = 10;
    PortQueues q(cfg);
    q.add_vc(1, ServiceCategory::Ubr);
    CHECK(q.enqueue(1, f.cell(0, 32), SimTime{}).outcome == EnqueueOutcome::Queued);
    CHECK(q.used_cells() == 1);
    CHECK(q.used_bits() == kCellBits);
    CHECK(q.used_bits() == 424);
}

TEST_CASE("CBR is served before UBR whatever the UBR backlog") {
    QFix f;
    PortQueueConfig cfg;
    cfg.capacity_cells = 1000;
    cfg.thresholds.efci = 1.0;  // marking off, so the test sees only the service order
    PortQueues q(cfg);
    q.add_vc(10, ServiceCategory::Ubr);
    q.add_vc(20, ServiceCategory::Cbr);

    // 100 UBR cells queue up first, then one CBR cell arrives.
    for (int i = 0; i < 100; ++i) REQUIRE(q.enqueue(10, f.cell(0, 32), SimTime{}).outcome == EnqueueOutcome::Queued);
    REQUIRE(q.enqueue(20, f.cell(0, 33), SimTime{}).outcome == EnqueueOutcome::Queued);

    // The very next cell out is the CBR one: it did not wait behind a single UBR cell.
    auto first = q.dequeue(SimTime{});
    REQUIRE(first.has_value());
    auto h = read_cell(*first);
    REQUIRE(h.has_value());
    CHECK(h->vci == 33);
    // And everything after it is UBR.
    for (int i = 0; i < 100; ++i) {
        auto pk = q.dequeue(SimTime{});
        REQUIRE(pk.has_value());
        CHECK(read_cell(*pk)->vci == 32);
    }
    CHECK_FALSE(q.dequeue(SimTime{}).has_value());
}

TEST_CASE("a CBR cell's queueing delay is bounded by its own category, not by the UBR backlog") {
    QFix f;
    PortQueueConfig cfg;
    cfg.capacity_cells = 10000;
    cfg.thresholds.efci = 1.0;
    PortQueues q(cfg);
    q.add_vc(10, ServiceCategory::Ubr);
    q.add_vc(20, ServiceCategory::Cbr);

    // A fat UBR backlog that never drains, and one CBR cell every 10 slots. The server takes one
    // cell per slot; the CBR cell must leave in the slot right after it arrives, every time.
    const SimTime slot = SimTime::from_us(1);
    std::uint64_t cbr_waits_over_one_slot = 0;
    double worst_cbr_wait = 0;
    SimTime t{};
    for (int step = 0; step < 300; ++step) {
        // The UBR source is greedy: two cells per slot, so the backlog only grows.
        (void)q.enqueue(10, f.cell(0, 32), t);
        (void)q.enqueue(10, f.cell(0, 32), t);
        const bool cbr_due = step % 10 == 0;
        SimTime cbr_in{};
        if (cbr_due) {
            cbr_in = t;
            REQUIRE(q.enqueue(20, f.cell(0, 33), t).outcome == EnqueueOutcome::Queued);
        }
        t = t + slot;
        auto pk = q.dequeue(t);
        REQUIRE(pk.has_value());
        if (cbr_due) {
            // The cell that came out is the CBR one.
            CHECK(read_cell(*pk)->vci == 33);
            const double wait = (t - cbr_in).seconds();
            worst_cbr_wait = std::max(worst_cbr_wait, wait);
            if (wait > slot.seconds() * 1.5) ++cbr_waits_over_one_slot;
        }
    }
    // Every CBR cell waited exactly one slot - one cell in service - however long the UBR queue
    // became. That is the protection the strict category order buys.
    CHECK(cbr_waits_over_one_slot == 0);
    CHECK_THAT(worst_cbr_wait, WithinRel(slot.seconds(), 1e-9));
    // And UBR really did absorb the slack: its queue is enormous.
    CHECK(q.used_cells() > 300);
}

TEST_CASE("round robin inside one category serves the VCs in registration order") {
    QFix f;
    PortQueueConfig cfg;
    cfg.capacity_cells = 100;
    cfg.thresholds.efci = 1.0;
    PortQueues q(cfg);
    q.add_vc(1, ServiceCategory::Ubr);
    q.add_vc(2, ServiceCategory::Ubr);
    q.add_vc(3, ServiceCategory::Ubr);
    for (int i = 0; i < 4; ++i) {
        (void)q.enqueue(1, f.cell(0, 41), SimTime{});
        (void)q.enqueue(2, f.cell(0, 42), SimTime{});
        (void)q.enqueue(3, f.cell(0, 43), SimTime{});
    }
    std::string order;
    while (auto pk = q.dequeue(SimTime{})) order += static_cast<char>('0' + (read_cell(*pk)->vci - 40));
    CHECK(order == "123123123123");
}

TEST_CASE("weighted round robin serves each VC its weight before moving on") {
    QFix f;
    PortQueueConfig cfg;
    cfg.capacity_cells = 100;
    cfg.scheme = ServiceScheme::WeightedRoundRobin;
    cfg.thresholds.efci = 1.0;
    PortQueues q(cfg);
    q.add_vc(1, ServiceCategory::Ubr, 3);
    q.add_vc(2, ServiceCategory::Ubr, 1);
    for (int i = 0; i < 6; ++i) {
        (void)q.enqueue(1, f.cell(0, 41), SimTime{});
        (void)q.enqueue(2, f.cell(0, 42), SimTime{});
    }
    std::string order;
    while (auto pk = q.dequeue(SimTime{})) order += static_cast<char>('0' + (read_cell(*pk)->vci - 40));
    // Three cells of VC 1 for every one of VC 2, until VC 1 runs out of cells after six of them;
    // from then on VC 2 has the port to itself.
    CHECK(order == "111211122222");
}

TEST_CASE("an empty VC is skipped without losing the turn of the next one") {
    QFix f;
    PortQueueConfig cfg;
    cfg.thresholds.efci = 1.0;
    PortQueues q(cfg);
    q.add_vc(1, ServiceCategory::Ubr);
    q.add_vc(2, ServiceCategory::Ubr);
    (void)q.enqueue(2, f.cell(0, 42), SimTime{});
    (void)q.enqueue(2, f.cell(0, 42), SimTime{});
    std::string order;
    while (auto pk = q.dequeue(SimTime{})) order += static_cast<char>('0' + (read_cell(*pk)->vci - 40));
    CHECK(order == "22");
}

TEST_CASE("a full buffer drops the cell and the rest of its PDU") {
    QFix f;
    PortQueueConfig cfg;
    cfg.capacity_cells = 3;
    cfg.thresholds.clp0_epd = 1.1;  // thresholds out of the way: only a genuinely full buffer
    cfg.thresholds.clp1_epd = 1.1;
    cfg.thresholds.clp0_ppd = 1.1;
    cfg.thresholds.clp1_ppd = 1.1;
    cfg.thresholds.efci = 1.0;
    PortQueues q(cfg);
    q.add_vc(1, ServiceCategory::Ubr);

    // A five-cell PDU into a three-cell buffer.
    CHECK(q.enqueue(1, f.cell(0, 32), SimTime{}).outcome == EnqueueOutcome::Queued);
    CHECK(q.enqueue(1, f.cell(0, 32), SimTime{}).outcome == EnqueueOutcome::Queued);
    CHECK(q.enqueue(1, f.cell(0, 32), SimTime{}).outcome == EnqueueOutcome::Queued);
    CHECK(q.enqueue(1, f.cell(0, 32), SimTime{}).outcome == EnqueueOutcome::DroppedFull);
    // The PDU is already broken, so the next cell goes as partial discard even though a slot
    // would now be free.
    auto out = q.dequeue(SimTime{});
    REQUIRE(out.has_value());
    CHECK(q.enqueue(1, f.cell(0, 32), SimTime{}).outcome == EnqueueOutcome::DroppedPpd);
    // The cell carrying the AUU bit is kept, so the receiver still sees where the PDU ended.
    CHECK(q.enqueue(1, f.cell(0, 32, kPtUserDataLast), SimTime{}).outcome == EnqueueOutcome::Queued);
    CHECK(q.used_cells() == 3);
    // Make room, and the next PDU starts clean: both discard flags cleared with the AUU cell.
    REQUIRE(q.dequeue(SimTime{}).has_value());
    CHECK(q.enqueue(1, f.cell(0, 32), SimTime{}).outcome == EnqueueOutcome::Queued);
    CHECK(q.dropped_full() == 1);
    CHECK(q.dropped_ppd() == 1);
}

TEST_CASE("early packet discard gives up a whole PDU at its first cell") {
    QFix f;
    PortQueueConfig cfg;
    cfg.capacity_cells = 10;
    cfg.thresholds.clp0_epd = 0.5;  // give up on a new PDU once the buffer is half full
    cfg.thresholds.clp1_epd = 0.4;
    cfg.thresholds.clp0_ppd = 1.0;
    cfg.thresholds.clp1_ppd = 1.0;
    cfg.thresholds.efci = 1.0;
    PortQueues q(cfg);
    q.add_vc(1, ServiceCategory::Ubr);

    // Fill to just under half with a PDU that is allowed in.
    for (int i = 0; i < 4; ++i) REQUIRE(q.enqueue(1, f.cell(0, 32), SimTime{}).outcome == EnqueueOutcome::Queued);
    REQUIRE(q.enqueue(1, f.cell(0, 32, kPtUserDataLast), SimTime{}).outcome == EnqueueOutcome::Queued);
    REQUIRE(q.used_cells() == 5);

    // A new PDU starts with the buffer at 50 %: every cell of it goes, the AUU cell included.
    CHECK(q.enqueue(1, f.cell(0, 32), SimTime{}).outcome == EnqueueOutcome::DroppedEpd);
    CHECK(q.enqueue(1, f.cell(0, 32), SimTime{}).outcome == EnqueueOutcome::DroppedEpd);
    CHECK(q.enqueue(1, f.cell(0, 32, kPtUserDataLast), SimTime{}).outcome == EnqueueOutcome::DroppedEpd);
    CHECK(q.dropped_epd() == 3);
    CHECK(q.used_cells() == 5);

    // Drain below the threshold and the next PDU is admitted again.
    for (int i = 0; i < 3; ++i) (void)q.dequeue(SimTime{});
    CHECK(q.enqueue(1, f.cell(0, 32), SimTime{}).outcome == EnqueueOutcome::Queued);
}

TEST_CASE("the four CLP thresholds are nested percentages, and the nesting orders them") {
    // The reference declares the four as nested percentages and composes them once, in its
    // attribute-reading function (`ams_tm_support.ex.c:1095-1098`, stored at `:1216-1219`): only
    // CLP0PPD is a percentage of the queue size, CLP1EPD is a percentage of CLP0PPD, and the
    // other two are percentages of bands between them measured up from CLP1EPD. Finding A2.
    const DiscardThresholds shipped{};
    CHECK_THAT(shipped.clp0_ppd, WithinAbs(1.000, 1e-12));
    CHECK_THAT(shipped.clp1_epd, WithinAbs(0.800, 1e-12));
    CHECK_THAT(shipped.clp0_epd, WithinAbs(0.980, 1e-12));
    CHECK_THAT(shipped.clp1_ppd, WithinAbs(0.971, 1e-12));

    // The shipped fractions and the shipped percentages are two statements of one default.
    const DiscardThresholds composed = compose_discard_thresholds(DiscardPercentages{});
    CHECK(composed.clp0_ppd == shipped.clp0_ppd);
    CHECK(composed.clp1_epd == shipped.clp1_epd);
    CHECK(composed.clp0_epd == shipped.clp0_epd);
    CHECK(composed.clp1_ppd == shipped.clp1_ppd);
    CHECK(composed.efci == shipped.efci);

    // What the construction buys: a CLP=1 PDU is given up before a CLP=0 one, and inside each CLP
    // the whole-PDU discard starts before the mid-PDU one. Read as four independent fractions of
    // the buffer the same numbers invert the middle pair -- 0.90 for CLP0EPD under 0.95 for
    // CLP1PPD -- and a fresh CLP=0 PDU was given up while a damaged CLP=1 one's tail was kept.
    const auto ordered = [](const DiscardThresholds& t) {
        return t.clp1_epd <= t.clp1_ppd && t.clp1_ppd <= t.clp0_epd && t.clp0_epd <= t.clp0_ppd;
    };
    CHECK(ordered(shipped));
    // And it is a property of the nesting, not of these four numbers: any percentages at all.
    CHECK(ordered(compose_discard_thresholds(DiscardPercentages{40.0, 95.0, 10.0, 99.0, 50.0})));
    CHECK(ordered(compose_discard_thresholds(DiscardPercentages{100.0, 0.0, 100.0, 100.0, 0.0})));
    CHECK(ordered(compose_discard_thresholds(DiscardPercentages{12.5, 100.0, 0.0, 50.0, 100.0})));
}

TEST_CASE("at the shipped thresholds a damaged CLP=1 tail goes before a fresh CLP=0 PDU") {
    QFix f;
    PortQueueConfig cfg;  // the shipped thresholds, deliberately untouched: this IS the claim
    cfg.capacity_cells = 1000;
    cfg.thresholds.efci = 1.0;  // marking off; this case is about discard alone
    PortQueues q(cfg);
    q.add_vc(1, ServiceCategory::Ubr);  // the filler
    q.add_vc(2, ServiceCategory::Ubr);  // carries one long CLP=1 PDU
    q.add_vc(3, ServiceCategory::Ubr);  // a fresh CLP=0 PDU, probed at 92 %
    q.add_vc(4, ServiceCategory::Ubr);  // another, probed at 97.5 %

    // Single-cell PDUs, which are never EPD-tested (finding A4), so the filler can reach any
    // occupancy without the thresholds under test getting in its way.
    const auto fill_to = [&](std::uint32_t n) {
        while (q.used_cells() < n)
            REQUIRE(q.enqueue(1, f.cell(0, 32, kPtUserDataLast), SimTime{}).outcome ==
                    EnqueueOutcome::Queued);
    };

    // The CLP=1 PDU starts while the port is quiet, so it is mid-PDU from here on and its later
    // cells are measured against CLP1PPD rather than CLP1EPD.
    fill_to(700);
    REQUIRE(q.enqueue(2, f.cell(0, 33, kPtUserData, Clp::Low), SimTime{}).outcome ==
            EnqueueOutcome::Queued);

    // 92 %: between the un-nested CLP0EPD of 0.90 and the un-nested CLP1PPD of 0.95, which is the
    // inversion itself. Nested, both are below their own threshold and both cells are kept.
    fill_to(920);
    CHECK(q.enqueue(2, f.cell(0, 33, kPtUserData, Clp::Low), SimTime{}).outcome ==
          EnqueueOutcome::Queued);
    CHECK(q.enqueue(3, f.cell(0, 34, kPtUserData, Clp::High), SimTime{}).outcome ==
          EnqueueOutcome::Queued);

    // 97.5 %: above the nested CLP1PPD of 0.971 and below the nested CLP0EPD of 0.98. The damaged
    // CLP=1 PDU's tail is dropped and the fresh CLP=0 PDU is still accepted, which is the ordering
    // the nesting exists to guarantee.
    fill_to(975);
    CHECK(q.enqueue(2, f.cell(0, 33, kPtUserData, Clp::Low), SimTime{}).outcome ==
          EnqueueOutcome::DroppedPpd);
    CHECK(q.enqueue(4, f.cell(0, 35, kPtUserData, Clp::High), SimTime{}).outcome ==
          EnqueueOutcome::Queued);
}

TEST_CASE("a CLP=1 cell is given up sooner than a CLP=0 cell") {
    QFix f;
    PortQueueConfig cfg;
    cfg.capacity_cells = 10;
    cfg.thresholds.clp0_epd = 0.8;
    cfg.thresholds.clp1_epd = 0.4;
    cfg.thresholds.clp0_ppd = 1.0;
    cfg.thresholds.clp1_ppd = 1.0;
    cfg.thresholds.efci = 1.0;
    PortQueues q(cfg);
    q.add_vc(1, ServiceCategory::Ubr);
    q.add_vc(2, ServiceCategory::Ubr);
    q.add_vc(3, ServiceCategory::Ubr);

    for (int i = 0; i < 5; ++i) REQUIRE(q.enqueue(1, f.cell(0, 32, kPtUserDataLast), SimTime{}).outcome ==
                                        EnqueueOutcome::Queued);
    REQUIRE(q.used_cells() == 5);  // 50 %
    // Above the CLP=1 threshold but below the CLP=0 one: the tagged PDU is the one that goes.
    // Both PDUs are MULTI-cell, because the reference never EPD-tests a single-cell one -- it
    // marks a cell that is both SOP and EOP as EOP and gates the test on SOP (finding A4). Each
    // starts on its own VC, so the dropped PDU's mid-PDU state cannot reach the other.
    CHECK(q.enqueue(2, f.cell(0, 33, kPtUserData, Clp::Low), SimTime{}).outcome ==
          EnqueueOutcome::DroppedEpd);
    CHECK(q.enqueue(3, f.cell(0, 34, kPtUserData, Clp::High), SimTime{}).outcome ==
          EnqueueOutcome::Queued);
}

TEST_CASE("a single-cell PDU is enqueued above the EPD threshold, where a multi-cell one is not") {
    QFix f;
    PortQueueConfig cfg;
    cfg.capacity_cells = 10;
    cfg.thresholds.clp0_epd = 0.5;
    cfg.thresholds.clp1_epd = 0.4;
    cfg.thresholds.clp0_ppd = 1.0;
    cfg.thresholds.clp1_ppd = 1.0;
    cfg.thresholds.efci = 1.0;
    PortQueues q(cfg);
    q.add_vc(1, ServiceCategory::Ubr);
    q.add_vc(2, ServiceCategory::Ubr);

    for (int i = 0; i < 5; ++i) REQUIRE(q.enqueue(1, f.cell(0, 32, kPtUserDataLast), SimTime{}).outcome ==
                                        EnqueueOutcome::Queued);
    REQUIRE(q.used_cells() == 5);  // 50 %, i.e. at the CLP=0 EPD threshold

    // A PDU of one cell is marked EOP, not SOP, so the reference's EPD test never sees it and its
    // LAST_CELL arm enqueues unconditionally (ams_atm_sw_v3.pr.c:2425). This is every bare TCP
    // acknowledgement over IP-over-ATM. Finding A4.
    CHECK(q.enqueue(2, f.cell(0, 33, kPtUserDataLast), SimTime{}).outcome == EnqueueOutcome::Queued);
    CHECK(q.dropped_epd() == 0);
    CHECK(q.used_cells() == 6);

    // And the narrowing is a narrowing, not a removal: a MULTI-cell PDU starting at the same
    // occupancy is still given up at its first cell.
    CHECK(q.enqueue(2, f.cell(0, 33, kPtUserData), SimTime{}).outcome == EnqueueOutcome::DroppedEpd);
    CHECK(q.dropped_epd() == 1);
}

TEST_CASE("EFCI is set on departure, on the cells left behind in that VC's own queue") {
    // The reference marks inside its transmit path (`ams_atm_sw_v3.pr.c:2527`, reached from
    // `:5046`/`:5087`), after the cell has already left the buffer, comparing that queue's
    // absolute cell count (`ams_qm_support.ex.c:421-432`) with a strict `>` against the threshold
    // (`ams_tm_support.ex.c:1845`). Finding A3: this port marked on arrival, against the whole
    // port's occupancy fraction, with `>=`.
    QFix f;
    PortQueueConfig cfg;
    cfg.capacity_cells = 10;
    cfg.thresholds.efci = 0.5;  // 5 cells
    cfg.thresholds.clp0_epd = 1.1;
    cfg.thresholds.clp1_epd = 1.1;
    cfg.thresholds.clp0_ppd = 1.1;
    cfg.thresholds.clp1_ppd = 1.1;
    PortQueues q(cfg);
    q.add_vc(1, ServiceCategory::Abr);

    // Nothing is decided on the way in, however full the port gets.
    for (int i = 0; i < 8; ++i)
        REQUIRE(q.enqueue(1, f.cell(0, 32), SimTime{}).outcome == EnqueueOutcome::Queued);
    REQUIRE(q.used_cells() == 8);
    CHECK(q.efci_marks() == 0);

    // On the way out: the cell is gone from the queue first, so the quantity is the backlog still
    // behind it -- 7, 6, 5, ... The first two clear the threshold of 5; the third leaves exactly 5
    // behind and the comparison is strict, so it does not.
    std::vector<bool> congested;
    for (int i = 0; i < 8; ++i) {
        auto pk = q.dequeue(SimTime{});
        REQUIRE(pk.has_value());
        congested.push_back(pt_is_congested(read_cell(*pk)->pt));
    }
    CHECK(congested == std::vector<bool>{true, true, false, false, false, false, false, false});
    CHECK(q.efci_marks() == 2);
}

TEST_CASE("EFCI measures one VC's backlog, not how full the port is") {
    // Two VCs of four cells each fill 80 % of the port, which is well over a threshold of 50 %,
    // but neither VC ever has more than four cells behind a departing one. The reference's
    // quantity is per queue, so nothing is marked at all. Finding A3.
    QFix f;
    PortQueueConfig cfg;
    cfg.capacity_cells = 10;
    cfg.thresholds.efci = 0.5;  // 5 cells
    cfg.thresholds.clp0_epd = 1.1;
    cfg.thresholds.clp1_epd = 1.1;
    cfg.thresholds.clp0_ppd = 1.1;
    cfg.thresholds.clp1_ppd = 1.1;
    PortQueues q(cfg);
    q.add_vc(1, ServiceCategory::Abr);
    q.add_vc(2, ServiceCategory::Abr);

    for (int i = 0; i < 4; ++i) {
        REQUIRE(q.enqueue(1, f.cell(0, 32), SimTime{}).outcome == EnqueueOutcome::Queued);
        REQUIRE(q.enqueue(2, f.cell(0, 33), SimTime{}).outcome == EnqueueOutcome::Queued);
    }
    REQUIRE(q.used_cells() == 8);
    REQUIRE(q.occupancy() > cfg.thresholds.efci);
    while (auto pk = q.dequeue(SimTime{})) CHECK_FALSE(pt_is_congested(read_cell(*pk)->pt));
    CHECK(q.efci_marks() == 0);
}

TEST_CASE("an OAM cell is never marked and never fed to the discard rules") {
    QFix f;
    PortQueueConfig cfg;
    cfg.capacity_cells = 10;
    cfg.thresholds.efci = 0.0;     // would mark everything
    cfg.thresholds.clp0_epd = 0.0; // would discard every new PDU
    PortQueues q(cfg);
    q.add_vc(1, ServiceCategory::Cbr);
    const EnqueueResult r = q.enqueue(1, f.cell(0, 32, kPtOamEndToEnd), SimTime{});
    CHECK(r.outcome == EnqueueOutcome::Queued);
    // A backlog behind it on the same VC, so that the departure test would fire on a user cell in
    // this very position. Single-cell PDUs, which the EPD rule never sees (finding A4).
    for (int i = 0; i < 3; ++i)
        REQUIRE(q.enqueue(1, f.cell(0, 32, kPtUserDataLast), SimTime{}).outcome ==
                EnqueueOutcome::Queued);

    auto pk = q.dequeue(SimTime{});
    REQUIRE(pk.has_value());
    CHECK(read_cell(*pk)->pt == kPtOamEndToEnd);  // untouched: not even the EFCI bit
    CHECK(q.efci_marks() == 0);
    // The next cell out of the same queue, at a smaller backlog, is marked -- so the OAM cell was
    // skipped because it is management traffic, not because the threshold was not met.
    auto next = q.dequeue(SimTime{});
    REQUIRE(next.has_value());
    CHECK(pt_is_congested(read_cell(*next)->pt));
    CHECK(q.efci_marks() == 1);
}

TEST_CASE("queueing delay statistics are the waits the cells really had") {
    QFix f;
    PortQueues q(PortQueueConfig{});
    q.add_vc(1, ServiceCategory::Ubr);
    (void)q.enqueue(1, f.cell(0, 32), SimTime{});
    (void)q.enqueue(1, f.cell(0, 32), SimTime::from_ms(1));
    (void)q.dequeue(SimTime::from_ms(2));  // waited 2 ms
    (void)q.dequeue(SimTime::from_ms(5));  // waited 4 ms
    CHECK(q.delay_samples() == 2);
    CHECK_THAT(q.delay_mean(), WithinRel(0.003, 1e-9));
    // Population standard deviation of {2 ms, 4 ms} is 1 ms.
    CHECK_THAT(q.delay_deviation(), WithinRel(0.001, 1e-9));
}

TEST_CASE("a cell for an unknown VC is refused rather than silently queued") {
    QFix f;
    PortQueues q(PortQueueConfig{});
    q.add_vc(1, ServiceCategory::Ubr);
    CHECK(q.enqueue(99, f.cell(0, 32), SimTime{}).outcome == EnqueueOutcome::NoSuchVc);
    CHECK(q.used_cells() == 0);
}

namespace {

// Drains `n` cells and returns their VCIs, which is how each category is identified below.
std::vector<std::uint32_t> drain(PortQueues& q, int n) {
    std::vector<std::uint32_t> out;
    for (int i = 0; i < n; ++i) {
        auto pk = q.dequeue(SimTime{});
        if (!pk.has_value()) break;
        out.push_back(read_cell(*pk)->vci);
    }
    return out;
}

// A port with one greedy CBR VC (VCI 33) and one greedy UBR VC (VCI 32), `depth` cells each.
PortQueues two_greedy(QFix& f, ServiceScheme scheme, std::array<std::int32_t, 5> weights, int depth) {
    PortQueueConfig cfg;
    cfg.capacity_cells = 1000;
    cfg.thresholds.efci = 1.0;  // marking off: the test sees only the service order
    cfg.scheme = scheme;
    cfg.class_weights = weights;
    PortQueues q(cfg);
    q.add_vc(10, ServiceCategory::Ubr);
    q.add_vc(20, ServiceCategory::Cbr);
    for (int i = 0; i < depth; ++i) {
        REQUIRE(q.enqueue(10, f.cell(0, 32), SimTime{}).outcome == EnqueueOutcome::Queued);
        REQUIRE(q.enqueue(20, f.cell(0, 33), SimTime{}).outcome == EnqueueOutcome::Queued);
    }
    return q;
}

}  // namespace

TEST_CASE("A1 the default rotates across the service categories instead of starving the lower ones") {
    QFix f;
    // Two backlogged categories. Round Robin is the reference's default
    // (`ams_tm_support.ex.c:449`), so the two take turns and neither waits for the other to
    // drain. Under strict priority by category -- what this port did until A1 closed -- the ten
    // CBR cells would all precede the ten UBR ones.
    PortQueues q = two_greedy(f, ServiceScheme::RoundRobin, {{1, 1, 1, 1, 1}}, 10);
    const std::vector<std::uint32_t> got = drain(q, 20);
    REQUIRE(got.size() == 20);
    const std::vector<std::uint32_t> alternating = {33, 32, 33, 32, 33, 32, 33, 32, 33, 32,
                                                    33, 32, 33, 32, 33, 32, 33, 32, 33, 32};
    CHECK(got == alternating);
    // The half-way point is the whole claim: five of each, not ten of one.
    CHECK(std::count(got.begin(), got.begin() + 10, 33u) == 5);
    CHECK(std::count(got.begin(), got.begin() + 10, 32u) == 5);
}

TEST_CASE("A1 Priority Queuing serves the categories strictly, by configured class weight") {
    QFix f;
    // The reference builds a priority array only under Priority Queuing, ordered by the queue's
    // own `Weight` (`ams_qm_support.ex.c:212-218`). With CBR carrying the highest weight it
    // drains before UBR gets a cell.
    PortQueues q = two_greedy(f, ServiceScheme::PriorityQueuing, {{5, 4, 3, 2, 1}}, 10);
    const std::vector<std::uint32_t> got = drain(q, 20);
    REQUIRE(got.size() == 20);
    CHECK(std::count(got.begin(), got.begin() + 10, 33u) == 10);
    CHECK(std::count(got.begin() + 10, got.end(), 32u) == 10);

    // Reverse the weights and the order reverses with them: the priority is the weight, not the
    // service category.
    QFix g;
    PortQueues r = two_greedy(g, ServiceScheme::PriorityQueuing, {{1, 2, 3, 4, 5}}, 10);
    const std::vector<std::uint32_t> rev = drain(r, 20);
    REQUIRE(rev.size() == 20);
    CHECK(std::count(rev.begin(), rev.begin() + 10, 32u) == 10);
    CHECK(std::count(rev.begin() + 10, rev.end(), 33u) == 10);
}

TEST_CASE("A1 equal class weights land on the reference's own tie-break") {
    QFix f;
    // `ams_qm_pq_priority_mapping_obtain` picks the maximum with `>=` while scanning upward
    // (`ams_qm_support.ex.c:262-268`), so with every weight the same the LAST queue wins -- here
    // UBR, the highest `ServiceCategory`. That is why the shipped weights are equal and a port
    // selecting Priority Queuing has to say what order it wants.
    PortQueues q = two_greedy(f, ServiceScheme::PriorityQueuing, {{1, 1, 1, 1, 1}}, 4);
    const std::vector<std::uint32_t> got = drain(q, 8);
    REQUIRE(got.size() == 8);
    CHECK(std::count(got.begin(), got.begin() + 4, 32u) == 4);
    CHECK(std::count(got.begin() + 4, got.end(), 33u) == 4);
}

// Delivery-rate sampling (issue #298), Linux tcp_rate.c behind src/cc_rate.cpp. The first three
// cases are ns-3's known answers, src/internet/test/tcp-rate-ops-test.cc (ns-3.46, GPL-2.0-only,
// Vivek Jain, Viyom Mittal, Mohit P. Tahiliani; ~/.cache/import-survey/ns-3.46/), re-driven on our
// sampler: the same packets at the same times, the same assertions. Where Linux and ns-3 differ
// the assertion follows Linux and says so.
#include <catch2/catch_test_macros.hpp>

#include <cstdint>
#include <vector>

#include "netlab/tcp/cc_rate.hpp"

using namespace netlab::tcp;
using netlab::tcp::cc::RateSampler;

namespace {
constexpr std::uint64_t ms(std::uint64_t v) { return v * 1000; }
}  // namespace

// ns-3 TcpRateLinuxBasicTest(cWnd 1000, tailSeq, nextTx, testCase): 100 one-byte packets sent
// every 10 ms, each delivered (cumulatively, in order) 100 ms after the previous delivery
// started, i.e. packet i at (i + 1) * 100 ms. Every packet must carry the delivered count at the
// time it was sent and the delivered time of the last delivery, or "now" when nothing was in
// flight; and the app-limited mark must be what CalculateAppLimited said at the send.
static void basic_test(std::uint32_t tail_seq, std::uint32_t next_tx, int test_case) {
    RateSampler r;
    r.set_sack(true);
    constexpr std::uint32_t mss = 1, cwnd = 1000;
    struct Ev {
        std::uint64_t t;
        bool send;
        int i;
    };
    std::vector<Ev> evs;
    for (int i = 0; i < 100; ++i) evs.push_back({ms(10) * static_cast<std::uint64_t>(i), true, i});
    for (int i = 0; i < 100; ++i) evs.push_back({ms(100) * static_cast<std::uint64_t>(i + 1), false, i});
    std::stable_sort(evs.begin(), evs.end(), [](const Ev& a, const Ev& b) { return a.t < b.t; });
    std::uint32_t delivered = 0;
    std::uint64_t delivered_time = 0;
    std::vector<bool> app_limited_at_send(100);
    for (const Ev& e : evs) {
        if (e.send) {
            const bool start_of_tx = r.packets_out() == 0;
            r.check_app_limited(tail_seq - next_tx, mss, cwnd);
            r.on_send(static_cast<Seq>(e.i), static_cast<Seq>(e.i + 1), e.t, false);
            const auto& rec = r.records().back();
            // "SKB should have delivered equal to current value of total delivered"
            CHECK(rec.delivered_bytes == delivered);
            CHECK(rec.delivered == delivered);
            // "SKB should have updated the delivered time to current value"
            if (start_of_tx)
                CHECK(rec.delivered_mstamp == e.t);
            else
                CHECK(rec.delivered_mstamp == delivered_time);
            app_limited_at_send[static_cast<std::size_t>(e.i)] = rec.app_limited;
        } else {
            r.ack_begin(e.t, mss);
            r.on_cum_ack(static_cast<Seq>(e.i), static_cast<Seq>(e.i + 1));
            (void)r.gen();
            ++delivered;
            delivered_time = e.t;
            CHECK(r.delivered_bytes() == delivered);
            CHECK(r.delivered_mstamp() == e.t);
            // ns-3: "SKB should have delivered time as Time::Max ()". Linux frees a cumulatively
            // acknowledged packet instead of marking it; it is gone from the record.
            CHECK((r.records().empty() || r.records().front().start != static_cast<Seq>(e.i)));
            if (test_case == 1) CHECK_FALSE(app_limited_at_send[static_cast<std::size_t>(e.i)]);  // "should not be applimited"
            if (test_case == 2) CHECK(app_limited_at_send[static_cast<std::size_t>(e.i)]);  // "should be applimited"
            CHECK(r.sample().is_app_limited == app_limited_at_send[static_cast<std::size_t>(e.i)]);
        }
    }
}

TEST_CASE("rate: ns-3 TcpRateLinuxBasicTest, SkbDelivered and SkbSent") { basic_test(20, 11, 1); }
TEST_CASE("rate: ns-3 TcpRateLinuxBasicTest, SkbDelivered and SkbSent with app limited data") {
    basic_test(11, 11, 2);
}

// ns-3 TcpRateLinuxWithBufferTest(segmentSize, "Checking rate sample values with arbitrary SACK
// Block"): ten segments out; two cumulative ACKs; a SACK of segment 4; a SACK of segments 3-4;
// a cumulative ACK to 5, which delivers one segment only, the two SACKed ones having been
// delivered already; then the rest acknowledged, five segments in one sample.
static void buffer_test(std::uint32_t seg) {
    RateSampler r;
    r.set_sack(true);
    const Seq head = 1;
    for (std::uint32_t i = 0; i < 10; ++i) r.on_send(head + i * seg, head + (i + 1) * seg, 0, false);
    std::uint64_t expected_delivered = 0;
    std::uint32_t expected_acked_sacked = 0;
    const auto check = [&] {
        CHECK(r.delivered_bytes() == expected_delivered);            // "Delivered data is not equal to expected delivered"
        CHECK(r.sample().acked_sacked_bytes == expected_acked_sacked);  // "AckedSacked bytes is not equal..."
        CHECK(r.sample().acked_sacked * seg == expected_acked_sacked);
    };
    const auto ack = [&](Seq prior, Seq to) {
        r.ack_begin(0, seg);
        r.on_cum_ack(prior, to);
    };
    const auto gen = [&] {
        const auto& s = r.gen();
        const_cast<cc::RateSample&>(s).acked_sacked_bytes = s.acked_sacked * seg;
    };
    // ACK 2 segments.
    for (std::uint32_t i = 1; i <= 2; ++i) {
        expected_delivered += seg;
        ack(head + (i - 1) * seg, head + i * seg);
        expected_acked_sacked = seg;
        gen();
        check();
    }
    // SACK segment 4 ([4*seg+1, 5*seg+1)).
    r.ack_begin(0, seg);
    r.on_sack_block(head + 4 * seg, head + 5 * seg);
    expected_delivered += seg;
    expected_acked_sacked = seg;
    gen();
    check();
    // SACK segments 3 and 4: the list now holds the old block too, and nothing is counted twice.
    r.ack_begin(0, seg);
    r.on_sack_block(head + 3 * seg, head + 4 * seg);
    r.on_sack_block(head + 4 * seg, head + 5 * seg);
    expected_delivered += seg;
    gen();
    check();
    // "Actual delivered should be increased by one segment even multiple blocks are acked."
    expected_delivered += seg;
    ack(head + 2 * seg, head + 5 * seg);
    gen();
    check();
    // ACK the rest of the segments: five in one sample.
    r.ack_begin(0, seg);
    for (std::uint32_t i = 6; i <= 10; ++i) {
        expected_delivered += seg;
        r.on_cum_ack(head + (i - 1) * seg, head + i * seg);
    }
    expected_acked_sacked = 5 * seg;
    gen();
    check();
    CHECK(r.packets_out() == 0);
    CHECK(r.sacked_out() == 0);
}

TEST_CASE("rate: ns-3 TcpRateLinuxWithBufferTest, arbitrary SACK block, 1000-byte segments") { buffer_test(1000); }
TEST_CASE("rate: ns-3 TcpRateLinuxWithBufferTest, arbitrary SACK block, 500-byte segments") { buffer_test(500); }

// ns-3 TcpRateLinuxWithSocketsTest ("Checking Rate sample value without/with SACK, one/two
// drop"): its two assertions are that a duplicate ACK without SACK leaves the rate sample alone,
// and that with SACK a duplicate ACK that SACKs nothing new leaves it alone. Here the same
// stream is scripted on the sampler: ten 500-byte segments, the 4th (ns-3's sequence 4001 with
// 1-based numbering is segment 8 of 500 bytes; any one segment does) dropped, the duplicate ACKs
// that follow, the retransmission and its cumulative ACK.
static void sockets_test(bool sack, int drops) {
    constexpr std::uint32_t seg = 500;
    RateSampler r;
    r.set_sack(sack);
    std::uint64_t t = ms(2000);
    for (std::uint32_t i = 0; i < 10; ++i) r.on_send(1 + i * seg, 1 + (i + 1) * seg, t, false);
    t += ms(100);
    // Segments 0..2 arrive and are acknowledged; segment 3 is lost (twice with two drops).
    Seq una = 1;
    for (std::uint32_t i = 1; i <= 3; ++i) {
        r.ack_begin(t, seg);
        r.on_cum_ack(una, 1 + i * seg);
        una = 1 + i * seg;
        const auto& s = r.gen();
        CHECK(s.delivered > 0);
        CHECK(s.interval_us > 0);
        t += ms(1);
    }
    const std::uint32_t delivered_before = r.delivered();
    // Duplicate ACKs for segments 4..9.
    for (std::uint32_t i = 4; i < 10; ++i) {
        r.ack_begin(t, seg);
        if (sack) {
            r.on_sack_block(1 + 4 * seg, 1 + (i + 1) * seg);
        } else {
            r.on_dupack_nosack();
        }
        r.mark_lost_rfc6675(seg, 3);
        const auto& s = r.gen();
        if (!sack) {
            // "RateSample should not update due to DupAcks": no packet is identified, so no
            // timing information, so Linux returns an invalid sample (delivered = interval = -1).
            CHECK_FALSE(s.prior_valid);
            CHECK(s.delivered == -1);
            CHECK(s.interval_us == -1);
        } else {
            CHECK(s.acked_sacked == 1);
            CHECK(s.delivered > 0);
        }
        t += ms(1);
    }
    // A duplicate ACK that SACKs nothing new: "RateSample should not update as nothing is acked
    // or sacked" (ns-3 compares the whole sample with the previous one).
    if (sack) {
        r.ack_begin(t, seg);
        r.on_sack_block(1 + 4 * seg, 1 + 10 * seg);
        const auto& s = r.gen();
        CHECK(s.acked_sacked == 0);
        CHECK_FALSE(s.prior_valid);
        CHECK(s.delivered == -1);
    }
    // Linux counts a duplicate ACK as a delivered packet without SACK (tcp_add_reno_sack), up to
    // packets_out - 1; with SACK each SACKed packet once.
    CHECK(r.delivered() - delivered_before == 6u);
    CHECK(r.lost_out() == (sack ? 1u : 0u));  // RFC 6675 IsLost marks the hole
    for (int d = 0; d < drops; ++d) {
        // The retransmission; with two drops it is lost too and resent after a timeout, which
        // marks everything outstanding and not SACKed lost (tcp_timeout_mark_lost) - seven
        // packets without SACK - and forgets the duplicate-ACK "SACKs" (tcp_reset_reno_sack).
        if (d == 1) r.mark_all_lost();
        r.on_send(1 + 3 * seg, 1 + 4 * seg, t, true);
        CHECK(r.lost_out() == (d == 1 && !sack ? 7u : 1u));
        CHECK(r.retrans_out() == 1u);
        t += ms(100);
    }
    r.ack_begin(t, seg);
    r.on_cum_ack(una, 1 + 10 * seg);
    const auto& s = r.gen();
    CHECK(s.is_retrans);
    CHECK(s.rtt_us == -1);  // Karn: a retransmission was acknowledged
    CHECK(r.packets_out() == 0);
    CHECK(r.packets_in_flight() == 0);
    CHECK(r.lost_out() == 0);
    CHECK(r.retrans_out() == 0);
    CHECK(r.sacked_out() == 0);
    // Linux's own accounting, not ten: after the timeout the cumulative ACK of seven packets
    // counts seven (tcp_remove_reno_sacks: acked - sacked_out, sacked_out having been reset), on
    // top of the six duplicate ACKs; and every packet marked lost counts once in tp->lost, the
    // retransmission that is lost again a second time.
    CHECK(r.delivered() == (!sack && drops == 2 ? 16u : 10u));
    CHECK(r.lost() == (!sack && drops == 2 ? 8u : static_cast<std::uint32_t>(drops)));
}

TEST_CASE("rate: ns-3 TcpRateLinuxWithSocketsTest, without SACK, one drop") { sockets_test(false, 1); }
TEST_CASE("rate: ns-3 TcpRateLinuxWithSocketsTest, with SACK, one drop") { sockets_test(true, 1); }
TEST_CASE("rate: ns-3 TcpRateLinuxWithSocketsTest, without SACK, two drops") { sockets_test(false, 2); }
TEST_CASE("rate: ns-3 TcpRateLinuxWithSocketsTest, with SACK, two drops") { sockets_test(true, 2); }

// draft-cheng-iccrg-delivery-rate-estimation section 3: a steady stream at a known rate gives
// samples at that rate, the interval being the longer of the send and the ACK phase.
TEST_CASE("rate: a paced stream at 1 packet per ms is measured at 1 packet per ms") {
    RateSampler r;
    r.set_sack(true);
    constexpr std::uint32_t seg = 1000;
    const std::uint64_t rtt = ms(50);
    // Packet i is sent at i ms and acknowledged at i ms + 50 ms.
    for (std::uint32_t i = 0; i < 200; ++i) {
        const std::uint64_t t = ms(i);
        // The ACKs due by now first, as the event order would have them.
        while (r.packets_out() > 0 && r.records().front().tstamp_us + rtt <= t) {
            const auto rec = r.records().front();
            r.ack_begin(rec.tstamp_us + rtt, seg);
            r.on_cum_ack(rec.start, rec.end);
            const auto& s = r.gen();
            if (rec.start >= 100 * seg) {
                REQUIRE(s.delivered > 0);
                // delivered / interval: one packet per 1000 us.
                CHECK(s.interval_us == static_cast<std::int64_t>(s.delivered) * 1000);
                CHECK(s.rtt_us == static_cast<std::int64_t>(rtt));
                CHECK_FALSE(s.is_app_limited);
            }
        }
        r.on_send(i * seg, (i + 1) * seg, t, false);
    }
    CHECK(r.min_rtt_us() == rtt);
    CHECK(r.srtt_us() >> 3 == rtt);
}

// Linux tcp_rate_check_app_limited and the bubble clearing in tcp_rate_gen.
TEST_CASE("rate: an app-limited bubble is marked until it is delivered") {
    RateSampler r;
    r.set_sack(true);
    r.check_app_limited(0, 1000, 10);  // nothing queued, nothing in flight
    CHECK(r.app_limited() == 1u);      // `(delivered + in_flight) ? : 1`
    r.on_send(0, 1000, 0, false);
    r.on_send(1000, 2000, 0, false);
    CHECK(r.records()[0].app_limited);
    r.ack_begin(ms(10), 1000);
    r.on_cum_ack(0, 1000);
    CHECK(r.gen().is_app_limited);
    CHECK(r.app_limited() == 1u);  // delivered (1) is not after app_limited (1)
    r.ack_begin(ms(11), 1000);
    r.on_cum_ack(1000, 2000);
    CHECK(r.gen().is_app_limited);  // the packet was sent inside the bubble
    CHECK(r.app_limited() == 0u);   // delivered (2) is after it: the bubble is gone
    r.on_send(2000, 3000, ms(11), false);
    CHECK_FALSE(r.records().back().app_limited);
}

// lib/win_minmax.c: the running max forgets a sample once the window has passed it.
TEST_CASE("rate: Linux's windowed max filter") {
    cc::Minmax m;
    m.reset(0, 0);
    CHECK(m.running_max(10, 1, 100) == 100);
    CHECK(m.running_max(10, 2, 50) == 100);
    CHECK(m.running_max(10, 5, 70) == 100);
    // Past the window from t = 1: the best of what is left.
    CHECK(m.running_max(10, 12, 60) == 70);
    CHECK(m.running_max(10, 30, 10) == 10);  // nothing left in window
    cc::Minmax n;
    n.reset(0, ~0u);
    CHECK(n.running_min(300000, 0, 5000) == 5000);
    CHECK(n.running_min(300000, 10, 7000) == 5000);
    CHECK(n.running_min(300000, 20, 4000) == 4000);
}

// DCTCP (RFC 8257) behind the congestion-control hook, the sender ported from Linux
// tcp_dctcp.c and the receiver from ns-3's TcpDctcp (src/cc_dctcp.cpp carries the provenance).
// Issue #294.
//
// Translated from ns-3's own tests (ns-3-dev 8e24dcabcfe202dd00184eb362b56cfc3064fcd9):
//  - src/internet/test/tcp-dctcp-test.cc (GPL-2.0-only, Copyright (c) 2017 NITK Surathkal):
//    TcpDctcpToLinuxReno "DCTCP falls to New Reno for slowstart", and TcpDctcpCodePointsTest
//    case 3 "ECE should only be sent by receiver when it receives CE flags". Its cases 1 and 2
//    (ECT on SYN, SYN-ACK and pure ACKs) are refused: the model marks new data only
//    (sim/docs/tcp.md, "Refused, by name").
//  - src/internet/test/tcp-dctcp-loss-test-suite.cc (GPL-2.0-only, Copyright (c) 2026 CTTC):
//    TcpDctcpLossSsThreshTest "DCTCP backs off to ~BytesInFlight * 0.5 on packet loss with
//    alpha=0" (ns-3 issue #1012).
#include <catch2/catch_test_macros.hpp>

#include <cstdio>

#include "dumbbell.hpp"
#include "netlab/tcp/cc.hpp"

using namespace netlab;
using namespace netlab::tcp;
using namespace netlab::tcp::testing;
using namespace netlab::process;

namespace {

cc::Sock sock(std::uint32_t cwnd, std::uint32_t ssthresh, std::uint32_t mss, bool ecn = true) {
    cc::Sock sk;
    sk.cwnd = cwnd;
    sk.ssthresh = ssthresh;
    sk.mss = mss;
    sk.ecn_ok = ecn;
    sk.is_cwnd_limited = true;
    return sk;
}

bool has(const SegRecord& r, std::uint32_t f) { return (r.flags & f) == f; }

}  // namespace

TEST_CASE("DCTCP (ns-3 tcp-dctcp-test): DCTCP falls to New Reno for slowstart") {
    // TcpDctcpToLinuxReno(2 * 1446, 1446, 4 * 1446, 2 segments acked): DCTCP's IncreaseWindow
    // equals TcpLinuxReno's, which in slow start adds the acknowledged segments up to ssthresh.
    auto ops = cc::make_congestion_ops(cc::Algorithm::dctcp);
    cc::Sock sk = sock(2 * 1446, 4 * 1446, 1446);
    ops->init(sk);
    ops->cong_avoid(sk, 2 * 1446);
    CHECK(sk.cwnd == 4 * 1446);
}

TEST_CASE("DCTCP (ns-3 tcp-dctcp-loss): backs off to ~BytesInFlight * 0.5 on packet loss with alpha=0") {
    // TcpDctcpLossSsThreshTest(20 * 1446, 1446, 20 * 1446): with alpha 0 the ECN reduction would
    // leave ssthresh at cwnd; a loss must halve it (RFC 8257 section 3.5). The connection asks
    // `ssthresh()` and then raises the loss event (a timeout) or enters Recovery (a fast
    // retransmission), as Linux's core does; dctcp_react_to_loss overrides on either.
    for (bool timeout : {true, false}) {
        auto ops = cc::make_congestion_ops(cc::Algorithm::dctcp, cc::Options{.dctcp_alpha_on_init = 0});
        cc::Sock sk = sock(20 * 1446, 20 * 1446, 1446);
        ops->init(sk);
        sk.ssthresh = ops->ssthresh(sk, 20 * 1446);
        CHECK(sk.ssthresh == 20 * 1446);  // alpha 0: cwnd - cwnd * alpha / 2
        if (timeout)
            ops->cwnd_event(sk, cc::CaEvent::loss);
        else
            ops->set_state(sk, cc::CaState::recovery);
        const std::uint32_t expected = std::max(20u * 1446 / 2, 2u * 1446);
        CHECK(sk.ssthresh + 1446 >= expected);
        CHECK(sk.ssthresh <= expected + 1446);
    }
}

TEST_CASE("DCTCP: alpha is the g = 1/16 moving average of the marked fraction, and ssthresh follows it") {
    // RFC 8257 section 3.3: alpha = (1 - g) alpha + g F once per window, cwnd = cwnd (1 - alpha/2).
    // Linux keeps alpha in 1/1024: alpha -= alpha >> 4, then += (marked << 6) / delivered.
    auto ops = cc::make_congestion_ops(cc::Algorithm::dctcp);
    cc::Sock sk = sock(100 * 1000, 0x7FFFFFFF, 1000);
    ops->init(sk);
    REQUIRE(cc::dctcp_probe_for_test(*ops)->alpha == 1024);
    auto window = [&](std::uint32_t marked_of_100) {
        // One window: 100 segments delivered, `marked` of them by ACKs carrying ECE.
        sk.snd_nxt += 100 * 1000;
        sk.snd_una = sk.snd_nxt;
        sk.delivered += 100 * 1000;
        sk.delivered_ce += marked_of_100 * 1000;
        ops->in_ack_event(sk, marked_of_100 > 0);
    };
    window(0);  // the first window ends at the initial next_seq (0): it only arms the next one
    std::uint32_t a = cc::dctcp_probe_for_test(*ops)->alpha;
    std::uint32_t expect = a;
    for (int i = 0; i < 10; ++i) {
        window(0);
        expect -= (expect >> 4) == 0 ? expect : expect >> 4;
        CHECK(cc::dctcp_probe_for_test(*ops)->alpha == expect);
    }
    // Half of every window marked: alpha settles at 512 (F = 1/2) to within the integer steps.
    for (int i = 0; i < 200; ++i) window(50);
    a = cc::dctcp_probe_for_test(*ops)->alpha;
    CHECK(a >= 500);
    CHECK(a <= 520);
    // ssthresh = cwnd - cwnd * alpha / 2048: three quarters of the window at alpha 1/2.
    const std::uint32_t ss = ops->ssthresh(sk, sk.cwnd) / 1000;
    CHECK(ss == 100 - (100 * a >> 11));
    CHECK(ss >= 74);
    CHECK(ss <= 76);
}

TEST_CASE("DCTCP without ECN falls back to Reno (Linux dctcp-reno)") {
    auto ops = cc::make_congestion_ops(cc::Algorithm::dctcp, cc::Options{.dctcp_alpha_on_init = 0});
    cc::Sock sk = sock(20 * 1000, 20 * 1000, 1000, false);
    ops->init(sk);
    CHECK(ops->ssthresh(sk, sk.cwnd) == 10 * 1000);
}

namespace {

ScenarioOpts dctcp_scenario(int packets, bool dctcp) {
    ScenarioOpts o;
    o.delay = ms(20);
    o.client_actions = {{ms(10), AppAction::Kind::open}, {ms(300), AppAction::Kind::send, 1000, 0, packets}};
    o.server_actions = {{ms(1), AppAction::Kind::listen}};
    const std::string alg = dctcp ? "DCTCP" : "Reference";
    o.client_attrs = {{"TCP Parameters.Maximum Segment Size", AttrValue{std::int64_t{1000}}},
                      {"TCP Parameters.Slow-Start Initial Count", AttrValue{std::int64_t{10}}},
                      {"TCP Parameters.Congestion Control Algorithm", AttrValue{alg}},
                      {"TCP Parameters.ECN Capability", AttrValue{std::string("Enabled")}}};
    o.server_attrs = {{"TCP Parameters.Maximum Segment Size", AttrValue{std::int64_t{1000}}},
                      {"TCP Parameters.Congestion Control Algorithm", AttrValue{alg}},
                      {"TCP Parameters.ECN Capability", AttrValue{std::string("Enabled")}},
                      {"TCP Parameters.Maximum ACK Segments", AttrValue{std::int64_t{2}}},
                      {"TCP Parameters.Maximum ACK Delay", AttrValue{0.2}}};
    return o;
}

}  // namespace

TEST_CASE("DCTCP (ns-3 tcp-dctcp-test case 3): ECE only on the ACK of a CE segment, whatever CWR says") {
    // The receiver echoes CE segment by segment: the ACK that covers the marked segment carries
    // ECE and the ACKs after it do not, with no CWR needed to clear it - where an RFC 3168
    // receiver keeps setting ECE until the sender's CWR arrives. With delayed ACKs (2 segments)
    // the change of CE state also flushes the ACK being delayed first, without ECE (RFC 8257
    // section 3.2), so the ECE ACK acknowledges exactly up to the end of the marked segment.
    for (bool dctcp : {true, false}) {
        auto s = make_scenario(dctcp_scenario(40, dctcp));
        auto counter = std::make_shared<std::atomic<int>>(0);
        const ObjId client_ip = s->client_ip;
        s->b->ip()->mark_ce = [client_ip, counter](ObjId from, const SegFields& f) {
            if (from != client_ip || f.data_len == 0 || (f.flags & flag::syn) != 0) return false;
            return counter->fetch_add(1, std::memory_order_relaxed) == 12;  // the 13th data segment
        };
        REQUIRE(s->b->run(sec(20)));
        CHECK(s->b->net().errors().empty());
        int ece = 0;
        Seq ece_ack = 0;
        for (const SegRecord& r : pure_acks_from(*s, false))
            if (has(r, flag::ece) && (r.flags & flag::syn) == 0) {
                ++ece;
                ece_ack = r.ack;
            }
        // The marked segment: the 13th data segment. Measured (DCTCP): the receiver, holding a
        // delayed ACK for the 12th, sends it without ECE, then the 13th's with ECE at once, then
        // the 14th's without ECE at once (the state changed back), and delays again from there.
        Seq marked_end = 0;
        int n = 0;
        for (const SegRecord& r : data_segs_from(*s, true))
            if (++n == 13) marked_end = r.seq + r.data_len;
        INFO((dctcp ? "DCTCP" : "RFC 3168") << " receiver: " << ece << " ECE acknowledgements");
        if (dctcp) {
            CHECK(ece == 1);
            CHECK(ece_ack == marked_end);
        } else {
            CHECK(ece >= 1);  // RFC 3168: from the marked arrival until the CWR
        }
    }
}

TEST_CASE("DCTCP on the dumbbell: a step-marking queue at K = 20 packets keeps the queue short and loses nothing") {
    // The router marks an ECT frame that finds 20 or more frames waiting (RFC 8257 section 3.1),
    // which is what the ip module's RED configuration "exponential weight 0, minimum = maximum
    // threshold = K, CE marking" does (sim/docs/tcp.md, "Refused, by name"). One DCTCP flow: after slow
    // start nothing is dropped, the link stays full, and the window sits near BDP + K rather
    // than BDP + buffer as CUBIC's does.
    DumbbellOpts o;
    o.ecn_k = 20;
    o.sender_attrs = {{"TCP Parameters.Congestion Control Algorithm", AttrValue{std::string("DCTCP")}},
                      {"TCP Parameters.Fast Retransmit", AttrValue{std::string("Enabled")}},
                      {"TCP Parameters.Fast Recovery", AttrValue{std::string("New Reno")}},
                      {"TCP Parameters.Selective ACK (SACK)", AttrValue{std::string("Enabled")}},
                      {"TCP Parameters.Slow-Start Initial Count", AttrValue{std::int64_t{10}}}};
    o.receiver_attrs = {{"TCP Parameters.Congestion Control Algorithm", AttrValue{std::string("DCTCP")}},
                        {"TCP Parameters.Selective ACK (SACK)", AttrValue{std::string("Enabled")}}};
    o.stop = sec(30);
    auto d = make_dumbbell(o);
    REQUIRE(d->b->run(o.stop));
    CHECK(d->b->net().errors().empty());
    const FlowSummary f = summarise(*d, 0, 10, 30);
    std::printf("dctcp goodput %.0f mean_cwnd %.1f max_cwnd %.0f recoveries %d rtos %d drops %llu marks %llu\n",
                f.goodput_bps, f.mean_cwnd, f.max_cwnd, f.recoveries, f.rtos,
                static_cast<unsigned long long>(d->counters->drops.load()),
                static_cast<unsigned long long>(d->counters->marks.load()));
    CHECK(d->counters->marks.load() > 0);
    CHECK(d->counters->drops.load() == 0);
    CHECK(f.recoveries == 0);
    CHECK(f.rtos == 0);
    CHECK(f.goodput_bps >= 0.99 * 9720388.0);  // the link's payload rate, as CUBIC fills it
    // BDP is 42 ms x 10 Mbit/s = 36 frames of 1502 bytes; K adds 20: the window stays far below
    // BDP + buffer (86 frames), where CUBIC's peaks (125560 bytes = 86 segments).
    CHECK(f.max_cwnd < 70 * 1460);
    CHECK(f.mean_cwnd > 36 * 1460);
}

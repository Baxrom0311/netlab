// Congestion control: slow start and congestion avoidance, timeout recovery, the three
// non-SACK flavours' cwnd trajectories against hand-computed expectations, ECN, the persist
// timer and the idle restart. Acceptance tests T-09, T-10, T-14, T-15, T-16, T-20, T-21, T-33.
#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <cmath>
#include <map>

#include "test_helpers.hpp"

using namespace netlab;
using namespace netlab::tcp;
using Catch::Approx;
using namespace netlab::tcp::testing;
using namespace netlab::process;
using Catch::Matchers::WithinAbs;

namespace {

// A bulk-transfer scenario with MSS 1000, a 65535-byte receive buffer and a receiver that
// acknowledges every segment at once, so the congestion window drives everything.
ScenarioOpts bulk_opts(SimTime delay, int packets, const std::string& flavour_attr_value,
                       std::int64_t initial_count = 2) {
    ScenarioOpts o;
    o.delay = delay;
    o.client_actions = {{ms(10), AppAction::Kind::open}, {ms(300), AppAction::Kind::send, 1000, 0, packets}};
    o.server_actions = {{ms(1), AppAction::Kind::listen}};
    o.client_attrs = {{"TCP Parameters.Maximum Segment Size", AttrValue{std::int64_t{1000}}},
                      {"TCP Parameters.Slow-Start Initial Count", AttrValue{initial_count}},
                      {"TCP Parameters.Receive Buffer", AttrValue{std::int64_t{65535}}}};
    o.server_attrs = {{"TCP Parameters.Maximum Segment Size", AttrValue{std::int64_t{1000}}},
                      {"TCP Parameters.Receive Buffer", AttrValue{std::int64_t{65535}}},
                      {"TCP Parameters.Maximum ACK Delay", AttrValue{0.0}}};
    if (flavour_attr_value == "Tahoe") {
        o.client_attrs.push_back({"TCP Parameters.Fast Retransmit", AttrValue{std::string("Enabled")}});
        o.client_attrs.push_back({"TCP Parameters.Fast Recovery", AttrValue{std::string("Disabled")}});
    } else if (flavour_attr_value == "Reno") {
        o.client_attrs.push_back({"TCP Parameters.Fast Retransmit", AttrValue{std::string("Enabled")}});
        o.client_attrs.push_back({"TCP Parameters.Fast Recovery", AttrValue{std::string("Reno")}});
    } else if (flavour_attr_value == "New Reno") {
        o.client_attrs.push_back({"TCP Parameters.Fast Retransmit", AttrValue{std::string("Enabled")}});
        o.client_attrs.push_back({"TCP Parameters.Fast Recovery", AttrValue{std::string("New Reno")}});
    } else if (flavour_attr_value == "Basic") {
        o.client_attrs.push_back({"TCP Parameters.Fast Retransmit", AttrValue{std::string("Disabled")}});
        o.client_attrs.push_back({"TCP Parameters.Fast Recovery", AttrValue{std::string("Disabled")}});
    }
    return o;
}

std::vector<double> values(const std::vector<Sample>& v) {
    std::vector<double> out;
    out.reserve(v.size());
    for (const Sample& s : v) out.push_back(s.value);
    return out;
}

// Drops the n-th data segment (counted over data segments leaving the client), once.
std::function<bool(ObjId, const SegFields&)> drop_nth_data(ObjId client_ip, int n,
                                                           std::shared_ptr<std::atomic<int>> counter) {
    return [client_ip, n, counter](ObjId from, const SegFields& f) {
        if (from != client_ip) return false;
        std::uint32_t len = f.data_len;
        if ((f.flags & flag::syn) != 0 && len > 0) --len;
        if ((f.flags & flag::fin) != 0 && len > 0) --len;
        if (len == 0) return false;
        return counter->fetch_add(1, std::memory_order_relaxed) == n;
    };
}

}  // namespace

TEST_CASE("T-09: slow start adds one MSS per acknowledgement and then congestion avoidance") {
    auto s = make_scenario(bulk_opts(ms(50), 40, "Reno"));
    REQUIRE(s->b->run(sec(20)));
    CHECK(s->b->net().errors().empty());
    auto cwnd = values(s->b->stat(s->client, "TCP Connection.Congestion Window Size (bytes)", 1));
    REQUIRE(cwnd.size() > 10);
    // The window is published once at the negotiation (the initial window) and then on every
    // acknowledgement: 2000, then +1000 per ACK while below ssthresh = 65535.
    CHECK(cwnd[0] == 2000);
    for (std::size_t i = 1; i < cwnd.size(); ++i) {
        const double expect = std::min(2000.0 + 1000.0 * static_cast<double>(i), 65535.0);
        if (expect < 65535.0) CHECK(cwnd[i] == expect);
    }
    // Growth is exponential per round trip: the number of segments in flight doubles.
    auto data = data_segs_from(*s, true);
    REQUIRE(data.size() >= 14);
    std::size_t first_round = 0, second_round = 0, third_round = 0;
    for (const SegRecord& r : data) {
        if (r.time == ms(300)) ++first_round;
        else if (r.time == ms(400)) ++second_round;
        else if (r.time == ms(500)) ++third_round;
    }
    CHECK(first_round == 2);
    CHECK(second_round == 4);
    CHECK(third_round == 8);
}

TEST_CASE("congestion avoidance adds MSS*MSS/cwnd once the window reaches ssthresh") {
    // A small explicit ssthresh is not configurable, so the test drives the window up to the
    // 65535-byte ceiling and checks the increment there.
    auto o = bulk_opts(ms(10), 200, "Reno", 4);
    auto s = make_scenario(o);
    REQUIRE(s->b->run(sec(20)));
    auto cwnd = values(s->b->stat(s->client, "TCP Connection.Congestion Window Size (bytes)", 1));
    REQUIRE(!cwnd.empty());
    std::size_t at_ceiling = 0;
    while (at_ceiling < cwnd.size() && cwnd[at_ceiling] < 65535) ++at_ceiling;
    REQUIRE(at_ceiling + 3 < cwnd.size());
    CHECK(cwnd[at_ceiling] == 65535);
    // MSS^2/cwnd = 1000000/65535 = 15 bytes per acknowledgement.
    CHECK(cwnd[at_ceiling + 1] == 65535 + 15);
    CHECK(cwnd[at_ceiling + 2] == 65535 + 15 + static_cast<double>(1000000 / (65535 + 15)));
}

TEST_CASE("T-10: a timeout halves ssthresh, restarts slow start and resends go-back-N") {
    auto o = bulk_opts(ms(50), 20, "Basic");
    auto s = make_scenario(o);
    auto counter = std::make_shared<std::atomic<int>>(0);
    s->b->ip()->drop = drop_nth_data(s->client_ip, 4, counter);  // the fifth data segment
    REQUIRE(s->b->run(sec(30)));
    CHECK(s->b->net().errors().empty());

    auto data = data_segs_from(*s, true);
    REQUIRE(data.size() > 6);
    const SegRecord& lost = data[4];
    // The retransmission happens on the slow-timer grid: ceil((ceil(t/G)*G + RTO)/G)*G.
    auto resends = filter(data, [&lost](const SegRecord& r) { return r.seq == lost.seq && r.time > lost.time; });
    REQUIRE(!resends.empty());
    // The timer is (re)armed by the last acknowledgement that advanced SND.UNA, which is the
    // same event that last updated the RTO statistic before the timeout fired.
    const double g = 0.5;
    auto rto_samples = s->b->stat(s->client, "TCP Connection.Retransmission Timeout (seconds)", 1);
    REQUIRE(!rto_samples.empty());
    double rto_used = 0;
    SimTime armed_at{};
    for (const Sample& smp : rto_samples)
        if (smp.time < resends[0].time) {
            rto_used = smp.value;
            armed_at = smp.time;
        }
    REQUIRE(rto_used > 0);
    const double tick_start = std::ceil(armed_at.seconds() / g) * g;
    const double expected = std::ceil((tick_start + rto_used) / g) * g;
    CHECK_THAT(resends[0].time.seconds(), WithinAbs(expected, 1e-9));
    CHECK(resends[0].seq == lost.seq);
    CHECK(resends[0].data_len == 1000);  // exactly one MSS from the head of the unacked data
    // After the timeout: cwnd = MSS and ssthresh = max(flight/2, 2*MSS).
    auto cwnd = values(s->b->stat(s->client, "TCP Connection.Congestion Window Size (bytes)", 1));
    bool saw_reset = false;
    for (double v : cwnd)
        if (v == 1000) saw_reset = true;
    CHECK(saw_reset);
    CHECK(s->b->stat_sum(s->client, "TCP.Retransmission Count") >= 1);
    // All data still arrives (go-back-N resumes).
    CHECK(s->rx_bytes.load() == 20000);
}

TEST_CASE("T-14: Tahoe fast retransmit resets the window and resumes with go-back-N") {
    auto o = bulk_opts(ms(50), 20, "Tahoe", 8);  // a window of 8 segments
    auto s = make_scenario(o);
    auto counter = std::make_shared<std::atomic<int>>(0);
    s->b->ip()->drop = drop_nth_data(s->client_ip, 0, counter);  // the first segment of the window
    REQUIRE(s->b->run(sec(30)));
    CHECK(s->b->net().errors().empty());
    auto data = data_segs_from(*s, true);
    REQUIRE(data.size() > 9);
    // The third duplicate acknowledgement triggers exactly one retransmission before any timeout.
    const Seq lost_seq = data[0].seq;
    auto resends = filter(data, [lost_seq](const SegRecord& r) { return r.seq == lost_seq && r.time > ms(300); });
    REQUIRE(!resends.empty());
    CHECK(resends[0].time == ms(400));  // one round trip after the window went out
    CHECK(s->b->stat_sum(s->client, "TCP.Retransmission Count") >= 1);
    auto cwnd = values(s->b->stat(s->client, "TCP Connection.Congestion Window Size (bytes)", 1));
    // Tahoe sets cwnd to one MSS after the fast retransmission.
    bool saw_one_mss = false;
    for (double v : cwnd)
        if (v == 1000) saw_one_mss = true;
    CHECK(saw_one_mss);
    CHECK(s->rx_bytes.load() == 20000);
}

TEST_CASE("T-15: Reno inflates the window during fast recovery and deflates on the new ACK") {
    auto o = bulk_opts(ms(50), 20, "Reno", 8);
    auto s = make_scenario(o);
    auto counter = std::make_shared<std::atomic<int>>(0);
    s->b->ip()->drop = drop_nth_data(s->client_ip, 0, counter);
    REQUIRE(s->b->run(sec(30)));
    CHECK(s->b->net().errors().empty());
    auto cwnd = values(s->b->stat(s->client, "TCP Connection.Congestion Window Size (bytes)", 1));
    // Flight size when the third duplicate arrives is 8 segments, so
    // ssthresh = max(8000/2, 2000) = 4000 and the window becomes ssthresh + 3*MSS = 7000.
    // On the first new acknowledgement the window drops back to ssthresh and that same ACK is
    // then still counted by the congestion-avoidance increment (the reference model falls through
    // to it instead of returning), so the sample is 4000 + 1000*1000/4000 = 4250.
    bool saw_inflated = false, saw_deflated = false;
    for (std::size_t i = 0; i + 1 < cwnd.size(); ++i) {
        if (cwnd[i] == 7000) saw_inflated = true;
        if (saw_inflated && cwnd[i] == 4250) saw_deflated = true;
    }
    CHECK(saw_inflated);
    CHECK(saw_deflated);
    CHECK(s->rx_bytes.load() == 20000);
}

TEST_CASE("T-16: New Reno retransmits one segment per partial acknowledgement") {
    auto o = bulk_opts(ms(50), 20, "New Reno", 8);
    auto s = make_scenario(o);
    // Drop the first and the third segment of the first window.
    auto counter = std::make_shared<std::atomic<int>>(0);
    const ObjId client_ip = s->client_ip;
    s->b->ip()->drop = [client_ip, counter](ObjId from, const SegFields& f) {
        if (from != client_ip) return false;
        std::uint32_t len = f.data_len;
        if ((f.flags & flag::syn) != 0 && len > 0) --len;
        if (len == 0) return false;
        const int n = counter->fetch_add(1, std::memory_order_relaxed);
        return n == 0 || n == 2;
    };
    REQUIRE(s->b->run(sec(30)));
    CHECK(s->b->net().errors().empty());
    CHECK(s->rx_bytes.load() == 20000);
    // Exactly one fast retransmission per loss, no timeout-driven burst.
    const double retrans = s->b->stat_sum(s->client, "TCP.Retransmission Count");
    CHECK(retrans >= 2);
    CHECK(retrans <= 4);
    // Finding T18. `tcp_new_reno_retransmit` ends with `tcp_seg_send_delay_stat_record`
    // (tcp_conn_v3.pr.c:7974), which writes the flight size whatever happened to the send buffer.
    // The partial-ACK resend here goes out through `send_segment` and not `send_data`, so until
    // 2026-12-20 it wrote nothing; the count is one higher than the resends it leaves out.
    CHECK(s->b->stat(s->client, "TCP Connection.Flight Size (bytes)", 1).size() == 34);
}

TEST_CASE("T-33: an idle period longer than the RTO restarts slow start") {
    auto o = bulk_opts(ms(50), 4, "Reno", 4);
    o.client_actions = {{ms(10), AppAction::Kind::open},
                        {ms(300), AppAction::Kind::send, 1000, 0, 4},
                        {sec(10), AppAction::Kind::send, 1000, 0, 4}};
    auto s = make_scenario(o);
    REQUIRE(s->b->run(sec(20)));
    CHECK(s->b->net().errors().empty());
    auto cwnd = s->b->stat(s->client, "TCP Connection.Congestion Window Size (bytes)", 1);
    REQUIRE(!cwnd.empty());
    // The second burst starts from the initial window again (4 * MSS).
    bool restarted = false;
    for (const Sample& smp : cwnd)
        if (smp.time >= sec(10) && smp.value == 4000) restarted = true;
    CHECK(restarted);
}

TEST_CASE("T-21: the persist timer probes a closed window") {
    // The receiver never grants a RECEIVE credit and uses a usage threshold, so its window
    // closes; the sender then probes with one byte per persist interval.
    ScenarioOpts o;
    o.delay = ms(50);
    o.client_actions = {{ms(10), AppAction::Kind::open}, {ms(300), AppAction::Kind::send, 1000, 0, 12}};
    o.server_actions = {{ms(1), AppAction::Kind::listen}};
    o.server_auto_receive = false;
    o.client_attrs = {{"TCP Parameters.Maximum Segment Size", AttrValue{std::int64_t{1000}}},
                      {"TCP Parameters.Slow-Start Initial Count", AttrValue{std::int64_t{4}}}};
    o.server_attrs = {{"TCP Parameters.Maximum Segment Size", AttrValue{std::int64_t{1000}}},
                      {"TCP Parameters.Receive Buffer", AttrValue{std::int64_t{4000}}},
                      {"TCP Parameters.Receive Buffer Usage Threshold", AttrValue{1.0}},
                      {"TCP Parameters.Maximum ACK Delay", AttrValue{0.0}}};
    auto s = make_scenario(o);
    REQUIRE(s->b->run(sec(20)));
    CHECK(s->b->net().errors().empty());
    // The receiver advertised a zero window at some point.
    auto acks = pure_acks_from(*s, false);
    bool zero_window = false;
    for (const SegRecord& r : acks)
        if (r.win == 0) zero_window = true;
    CHECK(zero_window);
    // The sender probed it with one-byte segments.
    auto data = data_segs_from(*s, true);
    int probes = 0;
    for (const SegRecord& r : data)
        if (r.data_len == 1) ++probes;
    CHECK(probes >= 1);
}

TEST_CASE("T-20: ECN negotiation, ECE echo and the window reduction") {
    ScenarioOpts o = bulk_opts(ms(50), 12, "Reno", 4);
    o.client_attrs.push_back({"TCP Parameters.ECN Capability", AttrValue{std::string("Enabled")}});
    o.server_attrs.push_back({"TCP Parameters.ECN Capability", AttrValue{std::string("Enabled")}});
    auto s = make_scenario(o);
    // Mark the third data segment of the client as congestion experienced.
    auto counter = std::make_shared<std::atomic<int>>(0);
    const ObjId client_ip = s->client_ip;
    s->b->ip()->mark_ce = [client_ip, counter](ObjId from, const SegFields& f) {
        if (from != client_ip || f.data_len == 0) return false;
        return counter->fetch_add(1, std::memory_order_relaxed) == 2;
    };
    REQUIRE(s->b->run(sec(20)));
    CHECK(s->b->net().errors().empty());
    REQUIRE(s->trace.size() >= 3);
    // The SYN carries ECE+CWR, the SYN-ACK carries ECE.
    CHECK(has_flags(s->trace[0], flag::syn | flag::ece | flag::cwr));
    CHECK(has_flags(s->trace[1], flag::syn | flag::ack | flag::ece));
    CHECK_FALSE(has_flags(s->trace[1], flag::cwr));
    // The receiver sets ECE on its acknowledgements after the marked arrival...
    auto server_acks = pure_acks_from(*s, false);
    bool ece_ack = false;
    for (const SegRecord& r : server_acks)
        if (has_flags(r, flag::ece)) ece_ack = true;
    CHECK(ece_ack);
    // ... and the sender answers with CWR on its next data segment and halves its window.
    auto data = data_segs_from(*s, true);
    bool cwr_data = false;
    for (const SegRecord& r : data)
        if (has_flags(r, flag::cwr)) cwr_data = true;
    CHECK(cwr_data);
    auto cwnd = values(s->b->stat(s->client, "TCP Connection.Congestion Window Size (bytes)", 1));
    bool halved = false;
    for (std::size_t i = 1; i < cwnd.size(); ++i)
        if (cwnd[i] < cwnd[i - 1]) halved = true;
    CHECK(halved);
}

TEST_CASE("a failed node freezes every TCP timer instead of resetting the connection") {
    // Section 13 item 17: while the surrounding node is down, a retransmission, delayed-ACK or
    // persist expiry does nothing - in particular the retransmission limit cannot abort the
    // connection - and the connection carries on after the node recovers.
    auto o = bulk_opts(ms(50), 20, "Reno", 4);
    o.client_actions = {{ms(10), AppAction::Kind::open},
                        {ms(300), AppAction::Kind::send, 1000, 0, 4},
                        {sec(100), AppAction::Kind::send, 1000, 0, 4}};
    auto s = make_scenario(o);
    // Every segment the client sends from 0.3 s on is lost, so its retransmission timer keeps
    // firing; the node is down for most of that time.
    auto counter = std::make_shared<std::atomic<int>>(0);
    const ObjId client_ip = s->client_ip;
    s->b->ip()->drop = [counter, client_ip](ObjId from, const SegFields& f) {
        if (from != client_ip) return false;
        std::uint32_t len = f.data_len;
        if ((f.flags & flag::syn) != 0 && len > 0) --len;
        if (len == 0) return false;
        counter->fetch_add(1, std::memory_order_relaxed);
        return true;
    };
    REQUIRE(s->b->fail(s->b->at(s->client).node, sec(1)));
    REQUIRE(s->b->recover(s->b->at(s->client).node, sec(90)));
    REQUIRE(s->b->run(sec(120)));
    CHECK(s->b->net().errors().empty());
    // Without the freeze the six data attempts would have been used up long before 90 s and the
    // connection would have been aborted with a RST.
    CHECK(s->b->stat_sum(s->client, "TCP.Connection Aborts (RST Sent)") == 0);
    CHECK(events_of(*s, "aborted").empty());
    auto data = data_segs_from(*s, true);
    REQUIRE(!data.empty());
    // No segment left the client while its node was down.
    for (const SegRecord& r : data) CHECK((r.time < sec(1) || r.time >= sec(90)));
    // And the connection is still there afterwards.
    CHECK(s->b->stat_sum(s->client, "TCP.Active Connection Count") == 1);
}

TEST_CASE("T11: every pure duplicate ACK publishes the congestion window") {
    // Reference: `tcp_cwnd_stat_update()` sits after the if/else-if at the end of
    // `tcp_frfr_processing` (`tcp_conn_v3.pr.c:1989`), and that procedure is called for every
    // pure duplicate ACK that has outstanding data behind it (:1330). So duplicates 1 and 2,
    // which change nothing, publish the window too, and on Tahoe so does every duplicate past
    // the threshold - the flavour has no inflation branch to take.
    auto o = bulk_opts(ms(50), 20, "Tahoe", 8);  // the whole 8-segment window leaves at 0.300 s
    auto s = make_scenario(o);
    auto counter = std::make_shared<std::atomic<int>>(0);
    s->b->ip()->drop = drop_nth_data(s->client_ip, 0, counter);  // the first segment of the window
    REQUIRE(s->b->run(sec(30)));
    CHECK(s->b->net().errors().empty());

    // The seven segments that got through all arrive at 0.350 s, the receiver answers each with
    // a duplicate acknowledgement at that instant and all seven reach the sender at 0.400 s.
    auto dup_acks = filter(s->trace, [](const SegRecord& r) {
        return r.time == ms(350) && r.data_len == 0 && (r.flags & flag::ack) != 0;
    });
    REQUIRE(dup_acks.size() == 7);

    auto cwnd = s->b->stat(s->client, "TCP Connection.Congestion Window Size (bytes)", 1);
    std::vector<double> at_400;
    for (const Sample& smp : cwnd)
        if (smp.time == ms(400)) at_400.push_back(smp.value);
    // Eight samples: one per duplicate, plus the extra one that `tcp_fast_retrans` writes for
    // itself on the third.
    // Duplicates 1 and 2 republish the window unchanged at 8000 bytes; the third collapses it
    // to one MSS (Tahoe) and the four after it republish that.
    REQUIRE(at_400.size() == 8);
    CHECK(at_400[0] == 8000);
    CHECK(at_400[1] == 8000);
    CHECK(at_400[2] == 1000);
    CHECK(at_400[3] == 1000);
    CHECK(at_400[7] == 1000);
}

TEST_CASE("T1: an ECN-marked SYN-ACK is treated as a congestion indication at setup") {
    // Reference: `tcp_ack_of_syn_check` (`tcp_conn_v3.pr.c:1224`) advances SND.UNA to `iss+1`
    // before `tcp_ecn_processing` (:1240) runs, and `snd_recover` is seeded to `iss` (:962), so
    // the once-per-window test `snd_una > snd_recover` (:1830) is already true on the first
    // segment of the connection. The ECE that RFC 3168 puts on a SYN-ACK purely as a negotiation
    // marker is therefore reacted to as congestion: `cwnd = max(cwnd/2, MSS)`,
    // `ssthresh = max(flight/2, 2*MSS)` - and flight is 0 at that moment - and CWR queued for the
    // next outgoing data segment. `tcp_ecn_processing` has no is-ECN-negotiated guard either.
    ScenarioOpts o;
    o.delay = ms(50);
    o.client_actions = {{ms(10), AppAction::Kind::open}, {ms(300), AppAction::Kind::send, 1460, 0, 40}};
    o.server_actions = {{ms(1), AppAction::Kind::listen}};
    o.client_preset = "Full-Featured";
    o.server_preset = "Full-Featured";
    o.client_attrs = {{"TCP Parameters.Maximum Segment Size", AttrValue{std::int64_t{1460}}},
                      {"TCP Parameters.Receive Buffer", AttrValue{std::int64_t{65535}}}};
    o.server_attrs = {{"TCP Parameters.Maximum Segment Size", AttrValue{std::int64_t{1460}}},
                      {"TCP Parameters.Receive Buffer", AttrValue{std::int64_t{65535}}},
                      {"TCP Parameters.Maximum ACK Delay", AttrValue{0.0}}};
    auto s = make_scenario(o);
    REQUIRE(s->b->run(sec(20)));
    CHECK(s->b->net().errors().empty());

    // The connection is established at 0.110 s. RFC 2414 makes the initial window 4380 for
    // MSS 1460; the SYN-ACK's ECE halves it in the same event, so the window the connection
    // enters ESTABLISHED with is 2190. (The 4380 sample before it is the establishment write of
    // sim/docs/tcp.md issue 14, which this finding does not touch.)
    auto cwnd = s->b->stat(s->client, "TCP Connection.Congestion Window Size (bytes)", 1);
    REQUIRE(cwnd.size() > 4);
    std::vector<double> at_estab;
    for (const Sample& smp : cwnd)
        if (smp.time == ms(110)) at_estab.push_back(smp.value);
    REQUIRE(at_estab.size() == 2);
    CHECK(at_estab[0] == 4380);
    CHECK(at_estab[1] == 2190);

    // CWR rides on the first data segment.
    auto data = data_segs_from(*s, true);
    REQUIRE(!data.empty());
    CHECK(data[0].time == ms(300));
    CHECK(has_flags(data[0], flag::cwr));

    // ssthresh is not a published statistic, so it is read off the trajectory. It was set to
    // 2*MSS = 2920 at setup, so the window leaves slow start almost immediately and from then on
    // grows by the congestion-avoidance increment MSS^2/cwnd. The first increment smaller than an
    // MSS is the signature of that, and it happens while the window is still below the initial
    // 4380: at 0.700 s the window goes from 2920 to 2920 + 1460*1460/2920 = 3650. Without the
    // reaction ssthresh stays at its initialised 1073725440 and this transfer never leaves slow
    // start at all, so no such increment exists anywhere in the series.
    std::size_t first_ca = cwnd.size();
    for (std::size_t i = 1; i < cwnd.size(); ++i) {
        const double d = cwnd[i].value - cwnd[i - 1].value;
        if (d > 0 && d < 1460) {
            first_ca = i;
            break;
        }
    }
    REQUIRE(first_ca < cwnd.size());
    CHECK(cwnd[first_ca].time == ms(700));
    CHECK(cwnd[first_ca - 1].value == 2920);
    CHECK(cwnd[first_ca].value == 2920 + 1460 * 1460 / 2920);
    CHECK(s->rx_bytes.load() == 40 * 1460);
}

TEST_CASE("T14: a zero-window update restarts the persist timer") {
    // Reference: the accepted-window-update branch cancels a pending persistence timer without
    // looking at the new window (`tcp_conn_v3.pr.c:1439-1442`), and the block after it
    // (:1444-1453) re-arms it from now when the window is still zero with nothing outstanding.
    // An acknowledgement that re-advertises a zero window therefore pushes the next probe out by
    // a whole persistence timeout instead of leaving it on its original schedule.
    const auto build = []() {
        ScenarioOpts o;
        o.delay = ms(50);
        o.client_actions = {{ms(10), AppAction::Kind::open}, {ms(300), AppAction::Kind::send, 1000, 0, 12}};
        // The server never grants a RECEIVE credit, so its window closes and stays closed, and it
        // sends packets of its own, each of which is an accepted window update carrying a zero
        // window.
        o.server_actions = {{ms(1), AppAction::Kind::listen},
                            {sec(3), AppAction::Kind::send, 50, 0, 1},
                            {sec(5), AppAction::Kind::send, 50, 0, 1},
                            {sec(7), AppAction::Kind::send, 50, 0, 1},
                            {sec(9), AppAction::Kind::send, 50, 0, 1}};
        o.server_auto_receive = false;
        o.client_attrs = {{"TCP Parameters.Maximum Segment Size", AttrValue{std::int64_t{1000}}},
                          {"TCP Parameters.Slow-Start Initial Count", AttrValue{std::int64_t{4}}},
                          {"TCP Parameters.Persistence Timeout", AttrValue{1.0}}};
        o.server_attrs = {{"TCP Parameters.Maximum Segment Size", AttrValue{std::int64_t{1000}}},
                          {"TCP Parameters.Receive Buffer", AttrValue{std::int64_t{4000}}},
                          {"TCP Parameters.Receive Buffer Usage Threshold", AttrValue{1.0}},
                          {"TCP Parameters.Maximum ACK Delay", AttrValue{0.0}}};
        return o;
    };
    auto s = make_scenario(build());
    REQUIRE(s->b->run(sec(12)));
    CHECK(s->b->net().errors().empty());

    // The receiver's window did close, and the sender did probe it.
    bool zero_window = false;
    for (const SegRecord& r : pure_acks_from(*s, false))
        if (r.win == 0) zero_window = true;
    CHECK(zero_window);
    std::vector<SimTime> probes;
    for (const SegRecord& r : data_segs_from(*s, true))
        if (r.data_len == 1) probes.push_back(r.time);
    REQUIRE(!probes.empty());
    // The probe series itself is the observable. Persistence 1.0 s on the 0.5 s slow-timer grid
    // puts probes 1.5 s apart. The server's segments at 5, 7 and 9 s each arrive while a persist
    // timer is pending and re-advertise a zero window, so each cancels that timer and re-arms it
    // from its own arrival: the spacing after 4.5 s becomes 2.0 s and the twelve-second run holds
    // six probes instead of eight. (Its 3 s segment coincides with a probe and changes
    // nothing.) The slow-timer tick at 12.0 s is at exactly the duration and never runs --
    // the reference never executes an event at exactly the duration (finding K60) -- so the
    // seventh probe this list held until 2026-12-22, at 12.0, is not sent.
    const std::vector<double> expect{1.5, 3.0, 4.5, 6.5, 8.5, 10.5};
    REQUIRE(probes.size() == expect.size());
    for (std::size_t i = 0; i < expect.size(); ++i) CHECK_THAT(probes[i].seconds(), WithinAbs(expect[i], 1e-9));
}

TEST_CASE("the CWND send-delay stopwatch is armed only on an event that sent data") {
    // Finding T7, window half. In the reference the whole arming block sits inside
    // `if (new_buffer_size < old_snd_buf_size)` (`tcp_conn_v3.pr.c:4426-4482`): the two window
    // stopwatches are started only on an event during which the send buffer actually shrank, and
    // only when something is still left in it (the `new_buffer_size > 0.0` test at `:4457`). An
    // event that sent nothing -- a pure ACK that did not open the window far enough, a timer that
    // found it still shut -- starts no clock at all, so `Send Delay (CWND)` is measured from the
    // last productive event rather than from the first blocked one.
    //
    // Ours armed on any event that ended with data left, so the clock started one round trip too
    // early and one extra sample was written.
    //
    // The Nagle stopwatch is NOT part of this half: the reference arms and writes it inside the
    // segment-size decision (`:5290-5316`), where a sub-MSS segment is either blocked or released.
    // T7 stays open for that.
    ScenarioOpts o = bulk_opts(ms(50), 40, "Reno", 2);
    auto s = make_scenario(o);
    REQUIRE(s->b->run(sec(20)));
    CHECK(s->b->net().errors().empty());
    const char* st = "TCP Connection.Send Delay (CWND) (sec)";
    const auto v = s->b->stat(s->client, st, 1);
    // 40 KB in slow start over a 100 ms round trip: every window-limited event that sent data
    // leaves more behind, so the clock is restarted on each of them and reads 0 at the next.
    CHECK(v.size() == 18);
    CHECK(s->b->stat_sum(s->client, st, 1) == Approx(0.3));
    REQUIRE_FALSE(v.empty());
    // The very first sample is the one that separates the two readings: measured from the
    // productive event it is 0, measured from the pure ACK that preceded it in the same recovery
    // it is a whole 100 ms round trip.
    CHECK(v.front().value == Approx(0.0));
}

// ---- T4: the fast-retransmit suppression flag -------------------------------------------------

TEST_CASE("T4: an event that only inflates the window sends nothing, and a partial ACK sends",
          "[tcp][findings][T4]") {
    // The reference's `fast_retransmit_occurring` is cleared once per received segment
    // (`tcp_conn_v3.pr.c:1003`) and makes `tcp_snd_data_process` return without sending
    // (`:4367-4368`). It is set at the TOP of the non-SACK duplicate-ACK branch (`:1952`), so the
    // New Reno "already in recovery, only inflate the window" case at `:1954-1960` still sends
    // nothing more. And `tcp_new_reno_retransmit` (`:7916-7979`) never sets it, so the partial
    // ACK's own event goes on to send whatever the window now allows.
    //
    // This tree had both the wrong way round: no flag on the inflate-only event, and a flag set
    // by the partial-ACK retransmit. Two losses in the first window of a twenty-segment New Reno
    // transfer show both at once.
    auto o = bulk_opts(ms(50), 20, "New Reno", 8);
    auto s = make_scenario(o);
    auto counter = std::make_shared<std::atomic<int>>(0);
    const ObjId client_ip = s->client_ip;
    s->b->ip()->drop = [client_ip, counter](ObjId from, const SegFields& f) {
        if (from != client_ip) return false;
        std::uint32_t len = f.data_len;
        if ((f.flags & flag::syn) != 0 && len > 0) --len;
        if (len == 0) return false;
        const int n = counter->fetch_add(1, std::memory_order_relaxed);
        return n == 0 || n == 2;   // the first and the third segment of the window
    };
    REQUIRE(s->b->run(sec(30)));
    CHECK(s->b->net().errors().empty());
    CHECK(s->rx_bytes.load() == 20000);

    auto data = data_segs_from(*s, true);
    REQUIRE(data.size() > 20);
    const Seq base = data[0].seq;   // the first byte of the transfer

    auto sent_at = [&data](Seq seq) {
        for (const SegRecord& r : data)
            if (r.seq == seq) return r.time;
        return SimTime::max();
    };

    // The window of eight leaves at 0.300 s; the third duplicate ACK of the lost first segment
    // arrives at 0.400 s and fast-retransmits it. Its partial acknowledgement is back at 0.500 s:
    // New Reno resends the second loss there and - because the reference does NOT set the flag on
    // that path - the same event sends the next new segment, the eleventh (base + 10000).
    CHECK(sent_at(base + 10000) == ms(500));
    // The duplicate ACKs that follow in the same round find New Reno already in recovery, so they
    // only inflate the window. With the flag set before that test, they send nothing: the twelfth
    // segment waits a whole round trip and leaves at 0.600 s, not 0.500 s.
    CHECK(sent_at(base + 11000) == ms(600));
    // The recovery is therefore one round trip longer end to end: the last segment of the twenty
    // leaves at 0.800 s where sending on the inflate-only events put it at 0.700 s.
    CHECK(sent_at(base + 19000) == ms(800));
}

// MEASURED (finding T15). The reference's New Reno partial-window deflation is
// `cwnd = cwnd - acked_bytes + snd_mss` (`tcp_conn_v3.pr.c:1710`) on three `TcpT_Size` values --
// `unsigned int` (`cwnd` `:500`, `acked_bytes` `:1692`, `include/tcp_v3.h:174`) -- with no guard,
// and the trace prints the result with `%u` (`:2103`). The register recorded this as PLAUSIBLE
// with an argument that it could not be reached, on the grounds that each duplicate ACK of a
// recovery inflates `cwnd` by one MSS (`:1962`, `:1984`) at least as fast as the cumulative jump
// the eventual partial ACK can make. A retransmission timeout inside the recovery destroys that
// bound: `tcp_timeout_retrans` sets `cwnd = snd_mss` (`:2577`) and, because the flavour is New
// Reno, does NOT move `snd_recover` (`:2564-2567` puts `snd_recover = snd_max` inside
// `if (tcp_flavor != TcpC_Flavor_New_Reno)`). The epoch's right edge therefore stays where the
// fast retransmit left it (`:2823`) while the window is back to one segment, and the next
// cumulative ACK is still a partial ACK.
//
// Here: twenty 1000-byte segments leave at once, segments 1 and 15 are lost, and the fast
// retransmit of segment 1 is lost as well, so the connection times out while in recovery. The
// timeout resend of segment 1 is acknowledged up to segment 15, which is 14000 bytes against a
// `cwnd` of 1000, so the deflation computes 1000 - 14000 + 1000 = -12000, i.e. 2^32 - 12000.
TEST_CASE("T15: a New Reno partial ACK after a timeout wraps the congestion window") {
    ScenarioOpts o;
    o.delay = ms(50);
    o.client_actions = {{ms(10), AppAction::Kind::open}, {ms(300), AppAction::Kind::send, 1000, 0, 20}};
    o.server_actions = {{ms(1), AppAction::Kind::listen}};
    o.client_attrs = {{"TCP Parameters.Maximum Segment Size", AttrValue{std::int64_t{1000}}},
                      {"TCP Parameters.Initial Sequence Number", AttrValue{std::int64_t{0}}},
                      {"TCP Parameters.Slow-Start Initial Count", AttrValue{std::int64_t{20}}},
                      {"TCP Parameters.Fast Retransmit", AttrValue{std::string("Enabled")}},
                      {"TCP Parameters.Fast Recovery", AttrValue{std::string("New Reno")}},
                      {"TCP Parameters.Selective ACK (SACK)", AttrValue{std::string("Disabled")}},
                      {"TCP Parameters.Receive Buffer", AttrValue{std::int64_t{65535}}}};
    o.server_attrs = {{"TCP Parameters.Maximum Segment Size", AttrValue{std::int64_t{1000}}},
                      {"TCP Parameters.Initial Sequence Number", AttrValue{std::int64_t{0}}},
                      {"TCP Parameters.Maximum ACK Delay", AttrValue{0.0}},
                      {"TCP Parameters.Selective ACK (SACK)", AttrValue{std::string("Disabled")}},
                      {"TCP Parameters.Receive Buffer", AttrValue{std::int64_t{65535}}}};
    auto s = make_scenario(o);
    auto first = std::make_shared<std::map<Seq, int>>();
    const ObjId client_ip = s->client_ip;
    s->b->ip()->drop = [first, client_ip](ObjId from, const SegFields& f) {
        if (from != client_ip || f.data_len == 0) return false;
        if (f.seq == 1u) return ++(*first)[1] <= 2;       // segment 1: original and fast retransmit
        if (f.seq == 14001u) return ++(*first)[14001] == 1;  // segment 15: original only
        return false;
    };
    REQUIRE(s->b->run(sec(20)));
    CHECK(s->b->net().errors().empty());

    // The hole at segment 15 keeps SND.UNA below SND.RECOVER (20001), so the acknowledgement of
    // the timeout resend is a partial ACK of 14000 bytes against a one-segment window.
    auto acks = pure_acks_from(*s, false);
    REQUIRE(!acks.empty());
    bool jumped = false;
    for (const SegRecord& r : acks)
        if (r.ack == 14001u) jumped = true;
    CHECK(jumped);

    // 1000 - 14000 + 1000 on `unsigned int`.
    const double wrapped = 4294967296.0 - 12000.0;
    auto cwnd = s->b->stat(s->client, "TCP Connection.Congestion Window Size (bytes)", 1);
    REQUIRE(!cwnd.empty());
    bool saw_wrap = false;
    for (const process::Sample& v : cwnd)
        if (v.value == wrapped) saw_wrap = true;
    CHECK(saw_wrap);
}

// MEASURED (finding T16). Every reference site that arms a retransmission timer for a FIN refuses
// to disturb one that is already pending: `tcp_fin_send` arms only inside
// `if ((op_ev_valid (retrans_evh) == OPC_FALSE) || (op_ev_pending (retrans_evh) == OPC_FALSE))`
// (`tcp_conn_v3.pr.c:5866-5873`), the FIN sent from `tcp_una_buf_process` goes through
// `tcp_retrans_timeout_check_and_schedule` (`:4810`) whose whole body sits inside the same test on
// both timers (`:7826-7827`), and the separate FIN in `tcp_snd_buf_process` (`:4945-4962`) arms
// nothing at all because it leaves `seg_sent_flag` false (`:4913`), which is what `:4967` tests.
// Ours cancelled the pending RTO and re-armed it from the FIN's send time, so a close while data
// is still unacknowledged pushed that data's retransmission out by up to one timer period.
TEST_CASE("T16: sending a FIN does not restart a pending retransmission timer") {
    ScenarioOpts o;
    o.delay = ms(50);
    o.client_actions = {{ms(10), AppAction::Kind::open},
                        {ms(300), AppAction::Kind::send, 1000, 0, 1},
                        {ms(800), AppAction::Kind::close}};
    o.server_actions = {{ms(1), AppAction::Kind::listen}};
    o.client_attrs = {{"TCP Parameters.Maximum Segment Size", AttrValue{std::int64_t{1000}}},
                      {"TCP Parameters.Initial Sequence Number", AttrValue{std::int64_t{0}}},
                      {"TCP Parameters.Initial RTO", AttrValue{1.0}},
                      {"TCP Parameters.Minimum RTO", AttrValue{0.5}},
                      {"TCP Parameters.Timer Granularity", AttrValue{0.5}}};
    o.server_attrs = {{"TCP Parameters.Maximum Segment Size", AttrValue{std::int64_t{1000}}},
                      {"TCP Parameters.Initial Sequence Number", AttrValue{std::int64_t{0}}},
                      {"TCP Parameters.Maximum ACK Delay", AttrValue{0.0}}};
    auto s = make_scenario(o);
    auto seen = std::make_shared<int>(0);
    const ObjId client_ip = s->client_ip;
    // Lose the data segment once, so the retransmission timer armed at 0.300 is still pending
    // when the FIN goes out at 0.800.
    s->b->ip()->drop = [seen, client_ip](ObjId from, const SegFields& f) {
        return from == client_ip && f.data_len == 1000u && f.seq == 1u && ++*seen == 1;
    };
    REQUIRE(s->b->run(sec(10)));
    CHECK(s->b->net().errors().empty());

    // `slow_fire` from 0.300 with a 0.5 s granularity and a 1.0 s RTO expires at 1.5; re-armed at
    // 0.800 it would expire at 2.0.
    SimTime resend = SimTime::max();
    bool first = true;
    for (const SegRecord& r : segs_from(*s, true)) {
        if (r.from != client_ip || r.seq != 1u || r.data_len != 1000u) continue;
        if (first) {
            first = false;
            continue;  // the original, dropped
        }
        resend = r.time;
        break;
    }
    REQUIRE(resend != SimTime::max());
    CHECK(resend.seconds() == Catch::Approx(1.5));
}

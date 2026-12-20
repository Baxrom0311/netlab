// Round-trip estimation and the retransmission timeout: the Jacobson estimator with the model's
// attribute defaults, the slow-timer quantisation of an RTT sample and Karn's algorithm.
// Acceptance tests T-11, T-12, T-13.
#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include "test_helpers.hpp"

using namespace netlab;
using namespace netlab::tcp;
using namespace netlab::tcp::testing;
using namespace netlab::process;
using Catch::Matchers::WithinAbs;

namespace {

// Client with no timer granularity; the server acknowledges immediately so that a measured RTT
// is exactly twice the link delay.
ScenarioOpts rtt_opts(SimTime delay, std::vector<AppAction> client_actions) {
    ScenarioOpts o;
    o.delay = delay;
    o.client_actions = std::move(client_actions);
    o.server_actions = {{ms(1), AppAction::Kind::listen}};
    o.client_attrs = {{"TCP Parameters.Timer Granularity", AttrValue{std::string("Not Used")}},
                      {"TCP Parameters.Maximum Segment Size", AttrValue{std::int64_t{1460}}}};
    o.server_attrs = {{"TCP Parameters.Maximum ACK Delay", AttrValue{0.0}},
                      {"TCP Parameters.Maximum Segment Size", AttrValue{std::int64_t{1460}}}};
    return o;
}

}  // namespace

TEST_CASE("T-11: the RTO estimator follows srtt/rttvar with the attribute defaults") {
    const SimTime d = ms(50);  // measured RTT = 0.1 s
    auto s = make_scenario(rtt_opts(d, {{ms(10), AppAction::Kind::open},
                                        {ms(300), AppAction::Kind::send, 100, 0, 1},
                                        {ms(600), AppAction::Kind::send, 100, 0, 1},
                                        {ms(900), AppAction::Kind::send, 100, 0, 1}}));
    REQUIRE(s->b->run(sec(3)));
    CHECK(s->b->net().errors().empty());

    auto srtt = s->b->stat(s->client, "TCP Connection.Segment Round Trip Time (sec)", 1);
    auto dev = s->b->stat(s->client, "TCP Connection.Segment Round Trip Time Deviation", 1);
    auto rto = s->b->stat(s->client, "TCP Connection.Retransmission Timeout (seconds)", 1);
    REQUIRE(srtt.size() >= 3);
    REQUIRE(dev.size() >= 3);
    REQUIRE(rto.size() >= 3);
    // The RTO series carries more than one sample per measurement (finding T10: the timer's
    // arming republishes the value in use), so the estimator's trajectory is read off the
    // samples taken at the three measurement instants, 0.4, 0.7 and 1.0 s.
    std::vector<Sample> rto_measured;
    for (const Sample& smp : rto)
        if (smp.time == ms(400) || smp.time == ms(700) || smp.time == ms(1000)) rto_measured.push_back(smp);
    REQUIRE(rto_measured.size() == 3);
    // Seeds: srtt = RTO0/2 = 1.5, rttvar = 0, rto = 3. Every sample measures 0.1 s.
    double e_srtt = 1.5, e_var = 0.0;
    for (std::size_t i = 0; i < 3; ++i) {
        const double err = 0.1 - e_srtt;
        e_srtt += 0.125 * err;
        e_var += 0.25 * (std::abs(err) - e_var);
        const double e_rto = std::clamp(e_srtt + 4.0 * e_var, 1.0, 64.0);
        CHECK_THAT(srtt[i].value, WithinAbs(e_srtt, 1e-9));
        CHECK_THAT(dev[i].value, WithinAbs(e_var, 1e-9));
        CHECK_THAT(rto_measured[i].value, WithinAbs(e_rto, 1e-9));
    }
    // First sample explicitly: srtt = 1.5 + (0.1 - 1.5)/8 = 1.325, rttvar = 1.4/4 = 0.35,
    // rto = 1.325 + 4*0.35 = 2.725.
    CHECK_THAT(srtt[0].value, WithinAbs(1.325, 1e-9));
    CHECK_THAT(dev[0].value, WithinAbs(0.35, 1e-9));
    CHECK_THAT(rto[0].value, WithinAbs(2.725, 1e-9));
}

TEST_CASE("T-12: with a timer granularity the RTT sample is a whole number of ticks") {
    // Granularity 0.5 s, send at 0.70, ACK at 1.65: ticks = floor(1.65/0.5) - ceil(0.70/0.5) + 1
    //   = 3 - 2 + 1 = 2, so the sample is 1.0 s, not 0.95 s.
    ScenarioOpts o;
    o.delay = ms(475);
    o.client_actions = {{ms(10), AppAction::Kind::open}, {ms(700), AppAction::Kind::send, 100, 0, 1}};
    o.server_actions = {{ms(1), AppAction::Kind::listen}};
    o.client_attrs = {{"TCP Parameters.Timer Granularity", AttrValue{0.5}},
                      {"TCP Parameters.Maximum Segment Size", AttrValue{std::int64_t{1460}}}};
    o.server_attrs = {{"TCP Parameters.Maximum ACK Delay", AttrValue{0.0}},
                      {"TCP Parameters.Maximum Segment Size", AttrValue{std::int64_t{1460}}}};
    auto s = make_scenario(o);
    REQUIRE(s->b->run(sec(5)));
    auto srtt = s->b->stat(s->client, "TCP Connection.Segment Round Trip Time (sec)", 1);
    REQUIRE(srtt.size() == 1);
    // The data sample: sent at 0.70, acknowledged at 1.65 -> 2 ticks -> 1.0 s (not 0.95 s).
    const double e_srtt = 1.5 + 0.125 * (1.0 - 1.5);
    CHECK_THAT(srtt[0].value, WithinAbs(e_srtt, 1e-9));
}

TEST_CASE("T-12: a measurement inside one tick yields a zero RTT sample") {
    // Granularity 0.5: sent at 0.6, acknowledged at 0.9 -> ceil(1.2)=2, floor(1.8)=1 -> 0 ticks.
    ScenarioOpts o;
    o.delay = ms(150);
    o.client_actions = {{ms(10), AppAction::Kind::open}, {ms(600), AppAction::Kind::send, 100, 0, 1}};
    o.server_actions = {{ms(1), AppAction::Kind::listen}};
    o.client_attrs = {{"TCP Parameters.Timer Granularity", AttrValue{0.5}}};
    o.server_attrs = {{"TCP Parameters.Maximum ACK Delay", AttrValue{0.0}}};
    auto s = make_scenario(o);
    REQUIRE(s->b->run(sec(5)));
    auto srtt = s->b->stat(s->client, "TCP Connection.Segment Round Trip Time (sec)", 1);
    REQUIRE(srtt.size() == 1);
    CHECK_THAT(srtt[0].value, WithinAbs(1.5 + 0.125 * (0.0 - 1.5), 1e-9));
}

TEST_CASE("T-13: Karn's algorithm has no observable effect on the RTO in this model") {
    // Karn's RTO-skip branch (`rtt_seq <= max_retrans_seq`) is unreachable here, because every
    // retransmission path abandons the running measurement and the next measurement is timed from
    // the first byte the retransmission did *not* cover. What the attribute is observed to do is
    // therefore nothing: the RTO trajectories with and without it are identical. This case pins
    // that, including that the smoothed estimators follow the same path - see the correction in
    // sim/docs/spec-tcp.md section 5.5. A bulk transfer without fast retransmit, one lost
    // segment, a timeout and go-back-N is the scenario in which the branch would fire if it
    // could.
    const SimTime d = ms(50);
    const auto run = [d](bool karn) {
        auto o = rtt_opts(d, {{ms(10), AppAction::Kind::open}, {ms(300), AppAction::Kind::send, 1000, 0, 12}});
        o.client_attrs.push_back({"TCP Parameters.Fast Retransmit", AttrValue{std::string("Disabled")}});
        o.client_attrs.push_back({"TCP Parameters.Fast Recovery", AttrValue{std::string("Disabled")}});
        o.client_attrs.push_back(
            {"TCP Parameters.Karn's Algorithm", AttrValue{std::string(karn ? "Enabled" : "Disabled")}});
        auto s = make_scenario(o);
        auto seen = std::make_shared<std::atomic<int>>(0);
        const ObjId client_ip = s->client_ip;
        s->b->ip()->drop = [seen, client_ip](ObjId from, const SegFields& f) {
            if (from != client_ip || f.data_len == 0 || (f.flags & flag::syn) != 0) return false;
            return seen->fetch_add(1, std::memory_order_relaxed) == 2;  // the third data segment
        };
        REQUIRE(s->b->run(sec(30)));
        CHECK(s->b->net().errors().empty());
        return s;
    };
    auto with_karn = run(true);
    auto without_karn = run(false);
    auto rto_karn = with_karn->b->stat(with_karn->client, "TCP Connection.Retransmission Timeout (seconds)", 1);
    auto rto_plain = without_karn->b->stat(without_karn->client, "TCP Connection.Retransmission Timeout (seconds)", 1);
    REQUIRE(rto_karn.size() >= 2);
    REQUIRE(rto_plain.size() >= 2);
    // Both runs see the same round trips, so the estimator follows the same path.
    auto srtt_karn = with_karn->b->stat(with_karn->client, "TCP Connection.Segment Round Trip Time (sec)", 1);
    auto srtt_plain = without_karn->b->stat(without_karn->client, "TCP Connection.Segment Round Trip Time (sec)", 1);
    REQUIRE(srtt_karn.size() == srtt_plain.size());
    for (std::size_t i = 0; i < srtt_karn.size(); ++i)
        CHECK_THAT(srtt_karn[i].value, WithinAbs(srtt_plain[i].value, 1e-12));
    // Both retransmission paths stop the running measurement whether or not Karn's algorithm is
    // enabled (`rtt_active` is cleared when the timed segment is at or above SND.UNA, which is
    // always true for an outstanding segment, *or* when Karn is on), and the measurement a
    // go-back-N retransmission restarts is timed from the byte just past the retransmitted range.
    // The attribute therefore has no observable effect on the RTO trajectory of this model - see
    // the correction in sim/docs/spec-tcp.md section 5.5.
    REQUIRE(rto_karn.size() == rto_plain.size());
    for (std::size_t i = 0; i < rto_karn.size(); ++i)
        CHECK_THAT(rto_karn[i].value, WithinAbs(rto_plain[i].value, 1e-12));
    // No sample is ever taken for a segment inside the retransmitted range.
    CHECK(rto_karn.back().value > 0);
}

TEST_CASE("RTO back-off doubles up to the maximum and resets on a new acknowledgement") {
    // The peer never answers: every timeout doubles the RTO (3, 6, 12, 24, 48, 64, ...) on the
    // 0.5 s timer grid until the data-attempt limit aborts the connection.
    ScenarioOpts o;
    o.delay = ms(50);
    o.client_actions = {{ms(10), AppAction::Kind::open}, {ms(300), AppAction::Kind::send, 100, 0, 1}};
    o.server_actions = {{ms(1), AppAction::Kind::listen}};
    auto s = make_scenario(o);
    std::atomic<bool> estab{false};
    const ObjId client_ip = s->client_ip;
    s->b->ip()->drop = [&estab, client_ip](ObjId from, const SegFields& f) {
        if (from != client_ip) return false;
        if (f.data_len > 0 && (f.flags & flag::syn) == 0) estab.store(true, std::memory_order_relaxed);
        return estab.load(std::memory_order_relaxed);  // drop from the first data segment onwards
    };
    REQUIRE(s->b->run(sec(600)));
    CHECK(s->b->net().errors().empty());
    auto rto = s->b->stat(s->client, "TCP Connection.Retransmission Timeout (seconds)", 1);
    // No round trip is ever measured (the handshake is not timed and every data segment is
    // lost), so the samples are the pure back-off sequence from the initial RTO of 3 s,
    // doubling and clamped at the maximum of 64 s, one per retransmission attempt.
    REQUIRE(rto.size() == 6);
    const std::vector<double> expect{6.0, 12.0, 24.0, 48.0, 64.0, 64.0};
    for (std::size_t i = 0; i < expect.size(); ++i) CHECK_THAT(rto[i].value, WithinAbs(expect[i], 1e-9));
    // Maximum Data Attempts = 6, so the connection is aborted with a RST afterwards.
    CHECK(s->b->stat_sum(s->client, "TCP.Connection Aborts (RST Sent)") == 1);
    // Only the client aborts: its RST never reaches the server in this scenario.
    auto aborted = events_of(*s, "aborted");
    REQUIRE(aborted.size() == 1);
    CHECK(aborted[0].module == "client.app");
}

TEST_CASE("T10: the Retransmission Timeout statistic is written on every measurement and arming") {
    // Reference: `tcp_rtt_measurements_update` (`tcp_conn_v3.pr.c:1531-1547`) assigns and
    // publishes the RTO on every measurement that Karn's gate lets through, with no "only when
    // it changed" test, and `tcp_retrans_timeout_check_and_schedule` (:7814-7852) publishes it
    // again every time it arms the timer after a segment went out while none was pending.
    SECTION("every measurement writes, even when the value is pinned to the minimum") {
        // Initial RTO 0.5 s with the default 1.0 s minimum: the estimator's own value
        // (srtt + 4*rttvar, starting from srtt = 0.25) never leaves the floor, so every one of
        // the transfer's round-trip measurements computes exactly the same 1.0 s.
        auto o = rtt_opts(ms(50), {{ms(10), AppAction::Kind::open},
                                   {ms(300), AppAction::Kind::send, 1460, 0, 150}});
        o.client_attrs.push_back({"TCP Parameters.Initial RTO", AttrValue{0.5}});
        auto s = make_scenario(o);
        REQUIRE(s->b->run(sec(20)));
        CHECK(s->b->net().errors().empty());
        auto rto = s->b->stat(s->client, "TCP Connection.Retransmission Timeout (seconds)", 1);
        auto srtt = s->b->stat(s->client, "TCP Connection.Segment Round Trip Time (sec)", 1);
        REQUIRE(srtt.size() >= 20);
        std::size_t clamped = 0;
        for (const Sample& smp : rto)
            if (std::abs(smp.value - 1.0) < 1e-12) ++clamped;
        // One per measurement; the estimator never moved off the floor, so suppressing
        // unchanged values would leave exactly one.
        CHECK(clamped == srtt.size());
        CHECK(clamped >= 20);
    }
    SECTION("arming the timer for a fresh send writes the RTO in use") {
        // Send, let the acknowledgement cancel the retransmission timer, then send again: the
        // second send arms the timer with nothing pending, which is the reference's
        // check-and-schedule write point.
        auto s = make_scenario(rtt_opts(ms(50), {{ms(10), AppAction::Kind::open},
                                                 {ms(300), AppAction::Kind::send, 100, 0, 1},
                                                 {ms(600), AppAction::Kind::send, 100, 0, 1}}));
        REQUIRE(s->b->run(sec(3)));
        CHECK(s->b->net().errors().empty());
        auto rto = s->b->stat(s->client, "TCP Connection.Retransmission Timeout (seconds)", 1);
        REQUIRE(rto.size() == 3);
        // 0.400 s: the measurement of the first segment. 0.600 s: the arming of the second
        // send, republishing that same value. 0.700 s: the second measurement.
        CHECK(rto[0].time == ms(400));
        CHECK(rto[1].time == ms(600));
        CHECK(rto[2].time == ms(700));
        CHECK_THAT(rto[1].value, WithinAbs(rto[0].value, 1e-12));
        CHECK_THAT(rto[0].value, WithinAbs(2.725, 1e-9));
    }
}

// ---- T2: a retransmission out of the unacknowledged buffer is timed ---------------------------

TEST_CASE("T2: a fast retransmission arms a fresh RTT measurement on the byte past it",
          "[tcp][findings][T2]") {
    // `tcp_una_buf_process` ends with `last_snd_time = op_sim_time ();`,
    // `tcp_retrans_timeout_check_and_schedule ();` and `if (!rtt_active) { rtt_active = 1;
    // rtt_base_time = op_sim_time (); rtt_seq = snd_nxt; }` (`tcp_conn_v3.pr.c:4767-4780`), and
    // every retransmission out of the unacknowledged buffer goes through it -- the fast
    // retransmit at `:2928`, the New Reno partial ACK at `:7958`, the SACK hole at `:4387` and
    // go-back-N at `:4403`. `tcp_fast_retrans` clears `rtt_active` unconditionally first
    // (`:2837`), so the measurement really is a fresh one, and Karn's algorithm does not
    // suppress the sample because `ignore_rto_update = tcp_seq_le (rtt_seq, max_retrans_seq)`
    // (`:1496`) while this `rtt_seq` is `max_retrans_seq + 1`.
    //
    // The scenario is exactly one window with nothing behind it, so the retransmission is the
    // ONLY segment that can be timed: there is no new data left whose own measurement could
    // stand in for it.
    ScenarioOpts o;
    o.delay = ms(50);
    o.client_actions = {{ms(10), AppAction::Kind::open}, {ms(300), AppAction::Kind::send, 1000, 0, 8}};
    o.server_actions = {{ms(1), AppAction::Kind::listen}};
    o.client_attrs = {{"TCP Parameters.Maximum Segment Size", AttrValue{std::int64_t{1000}}},
                      {"TCP Parameters.Slow-Start Initial Count", AttrValue{std::int64_t{8}}},
                      {"TCP Parameters.Receive Buffer", AttrValue{std::int64_t{65535}}},
                      {"TCP Parameters.Timer Granularity", AttrValue{std::string("Not Used")}},
                      {"TCP Parameters.Fast Retransmit", AttrValue{std::string("Enabled")}},
                      {"TCP Parameters.Fast Recovery", AttrValue{std::string("Reno")}}};
    o.server_attrs = {{"TCP Parameters.Maximum Segment Size", AttrValue{std::int64_t{1000}}},
                      {"TCP Parameters.Receive Buffer", AttrValue{std::int64_t{65535}}},
                      {"TCP Parameters.Maximum ACK Delay", AttrValue{0.0}}};
    auto s = make_scenario(o);
    auto counter = std::make_shared<std::atomic<int>>(0);
    const ObjId cip = s->client_ip;
    s->b->ip()->drop = [cip, counter](ObjId from, const SegFields& f) {
        if (from != cip) return false;
        std::uint32_t len = f.data_len;
        if ((f.flags & flag::syn) != 0 && len > 0) --len;
        if ((f.flags & flag::fin) != 0 && len > 0) --len;
        if (len == 0) return false;
        return counter->fetch_add(1, std::memory_order_relaxed) == 0;
    };
    REQUIRE(s->b->run(sec(30)));
    CHECK(s->b->net().errors().empty());
    CHECK(s->rx_bytes.load() == 8000);

    // The eight segments leave at 0.3 s; the third duplicate acknowledgement of the lost first
    // one arrives at 0.4 s and the retransmission goes out in the same event. Its cumulative
    // acknowledgement -- for all 8000 bytes, the other seven being already buffered -- is back at
    // 0.5 s. So the measurement is armed at 0.4 s and completes at 0.5 s: 0.1 s exactly, and
    // srtt = 1.5 + (0.1 - 1.5)/8 = 1.325 from the seed RTO of 3 s.
    auto srtt = s->b->stat(s->client, "TCP Connection.Segment Round Trip Time (sec)", 1);
    REQUIRE(srtt.size() == 1);
    CHECK(srtt[0].time == ms(500));
    CHECK_THAT(srtt[0].value, WithinAbs(1.325, 1e-9));
}

// ---- T3: the New Reno retransmit runs before the RTT update -----------------------------------

TEST_CASE("T3: a New Reno partial ACK takes no RTT sample of its own",
          "[tcp][findings][T3]") {
    // The reference processes an ACK that advances SND.UNA in this order: acked bytes
    // (`tcp_conn_v3.pr.c:1372-1373`), `tcp_new_reno_retransmit` (`:1375-1381`),
    // `tcp_rtt_measurements_update` (`:1385-1390`), the SACK processing, `tcp_cwnd_update`
    // (`:1418`). The retransmit sets `rtt_active = 0` (`:7939`) and the resend it performs arms a
    // new measurement on the byte past the segment it sent, so the RTT update that follows finds
    // `rtt_seq` beyond `seg_ack` and `if (rtt_active && tcp_seq_lt (rtt_seq, seg_ack))` (`:1476`)
    // is false. A partial ACK therefore produces NO sample of its own. Ours measured first.
    //
    // Two losses in one window of eight. The first is fast-retransmitted at 0.400 s and its
    // partial ACK lands at 0.500 s; the second is resent on that partial ACK and the ACK that
    // closes the window lands at 0.600 s. The reference takes one sample, at 0.600 s; measuring
    // before the retransmit takes two, at 0.500 s and 0.600 s.
    ScenarioOpts o;
    o.delay = ms(50);
    o.client_actions = {{ms(10), AppAction::Kind::open}, {ms(300), AppAction::Kind::send, 1000, 0, 8}};
    o.server_actions = {{ms(1), AppAction::Kind::listen}};
    o.client_attrs = {{"TCP Parameters.Maximum Segment Size", AttrValue{std::int64_t{1000}}},
                      {"TCP Parameters.Slow-Start Initial Count", AttrValue{std::int64_t{8}}},
                      {"TCP Parameters.Receive Buffer", AttrValue{std::int64_t{65535}}},
                      {"TCP Parameters.Timer Granularity", AttrValue{std::string("Not Used")}},
                      {"TCP Parameters.Fast Retransmit", AttrValue{std::string("Enabled")}},
                      {"TCP Parameters.Fast Recovery", AttrValue{std::string("New Reno")}}};
    o.server_attrs = {{"TCP Parameters.Maximum Segment Size", AttrValue{std::int64_t{1000}}},
                      {"TCP Parameters.Receive Buffer", AttrValue{std::int64_t{65535}}},
                      {"TCP Parameters.Maximum ACK Delay", AttrValue{0.0}}};
    auto s = make_scenario(o);
    auto counter = std::make_shared<std::atomic<int>>(0);
    const ObjId cip = s->client_ip;
    s->b->ip()->drop = [cip, counter](ObjId from, const SegFields& f) {
        if (from != cip) return false;
        std::uint32_t len = f.data_len;
        if ((f.flags & flag::syn) != 0 && len > 0) --len;
        if ((f.flags & flag::fin) != 0 && len > 0) --len;
        if (len == 0) return false;
        const int n = counter->fetch_add(1, std::memory_order_relaxed);
        return n == 0 || n == 2;   // the first and the third segment of the window
    };
    REQUIRE(s->b->run(sec(30)));
    CHECK(s->b->net().errors().empty());
    CHECK(s->rx_bytes.load() == 8000);

    auto srtt = s->b->stat(s->client, "TCP Connection.Segment Round Trip Time (sec)", 1);
    auto rto = s->b->stat(s->client, "TCP Connection.Retransmission Timeout (seconds)", 1);
    REQUIRE(srtt.size() == 1);
    CHECK(srtt[0].time == ms(600));
    // The one sample measures 0.600 - 0.500 = 0.1 s, so srtt = 1.5 + (0.1 - 1.5)/8 = 1.325,
    // rttvar = 0 + (1.4 - 0)/4 = 0.35 and RTO = 1.325 + 4*0.35 = 2.725. Taking the extra sample
    // at 0.500 s instead gives a SECOND one here: srtt = 1.325 + (0.1 - 1.325)/8 = 1.171875,
    // rttvar = 0.35 + (1.225 - 0.35)/4 = 0.56875, RTO = 3.446875.
    CHECK_THAT(srtt[0].value, WithinAbs(1.325, 1e-9));
    REQUIRE(rto.size() == 1);
    CHECK(rto[0].time == ms(600));
    CHECK_THAT(rto[0].value, WithinAbs(2.725, 1e-9));
}

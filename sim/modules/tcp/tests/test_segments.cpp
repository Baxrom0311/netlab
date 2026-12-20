// Segment construction and the receive/send decisions: on-wire sizes, delayed-ACK grid, Nagle,
// sender and receiver silly-window avoidance, window scaling, timestamps, MSS negotiation.
// Acceptance tests T-01, T-04, T-05, T-06, T-07, T-08, T-18, T-19, T-31, T-32.
#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <cmath>

#include "netlab/netaddr/headers.hpp"
#include "test_helpers.hpp"

using namespace netlab;
using namespace netlab::tcp;
using namespace netlab::tcp::testing;
using namespace netlab::process;

namespace {

constexpr std::uint32_t kClientIp = 0xC0A80001;
constexpr std::uint32_t kServerIp = 0xC0A80002;

struct Pair {
    std::vector<AppEvent> log;
    std::vector<SegRecord> trace;
    std::unique_ptr<NetBuilder> b;
    int client = 0, server = 0;
    std::atomic<std::uint64_t> rx_bytes{0};
    std::atomic<std::uint64_t> rx_packets{0};
};

std::unique_ptr<Pair> make_pair(SimTime delay, std::vector<AppAction> client_actions,
                                std::vector<AppAction> server_actions,
                                const std::vector<std::pair<std::string, AttrValue>>& attrs = {},
                                bool server_receives = true,
                                const std::vector<std::pair<std::string, AttrValue>>& node_attrs = {}) {
    auto p = std::make_unique<Pair>();
    p->b = std::make_unique<NetBuilder>(NetworkConfig{.seed = 1});
    p->b->ip()->trace = &p->trace;
    AppScript server;
    server.actions = std::move(server_actions);
    server.local_port = 80;
    server.log = &p->log;
    server.auto_receive = server_receives;
    server.bytes_received = &p->rx_bytes;
    server.packets_received = &p->rx_packets;
    AppScript client;
    client.actions = std::move(client_actions);
    client.local_port = TCPC_PORT_UNSPEC;
    client.rem_port = 80;
    client.rem_addr = netaddr::Ipv4Address{kServerIp};
    client.log = &p->log;
    p->client = p->b->add_node("client", netaddr::Ipv4Address{kClientIp}, std::move(client), "Default", attrs);
    p->server = p->b->add_node("server", netaddr::Ipv4Address{kServerIp}, std::move(server), "Default", attrs);
    for (const auto& [n, v] : node_attrs) {
        p->b->net().set_attr(p->b->at(p->client).node, n, v);
        p->b->net().set_attr(p->b->at(p->server).node, n, v);
    }
    p->b->link(p->client, p->server, delay);
    return p;
}

// Segments carrying payload (the SYN and FIN sequence numbers do not count as data).
std::vector<SegRecord> data_segs(const std::vector<SegRecord>& trace, ObjId from) {
    return filter(trace, [from](const SegRecord& r) {
        std::uint32_t len = r.data_len;
        if (has_flags(r, flag::syn) && len > 0) --len;
        if (has_flags(r, flag::fin) && len > 0) --len;
        return r.from == from && len > 0;
    });
}
std::vector<SegRecord> pure_acks(const std::vector<SegRecord>& trace, ObjId from) {
    return filter(trace, [from](const SegRecord& r) {
        return r.from == from && r.data_len == 0 && has_flags(r, flag::ack) && !has_flags(r, flag::syn) &&
               !has_flags(r, flag::fin) && !has_flags(r, flag::rst);
    });
}

}  // namespace

TEST_CASE("T-01: on-wire segment sizes without options") {
    auto p = make_pair(ms(50), {{ms(10), AppAction::Kind::open}, {ms(300), AppAction::Kind::send, 1000, 0, 1}},
                       {{ms(1), AppAction::Kind::listen}},
                       {{"TCP Parameters.Maximum Segment Size", AttrValue{std::int64_t{1460}}}});
    REQUIRE(p->b->run(sec(3)));
    REQUIRE(p->trace.size() >= 4);
    CHECK(p->trace[0].bytes == 24);  // SYN: 20 + MSS option
    CHECK(p->trace[1].bytes == 24);  // SYN-ACK
    CHECK(p->trace[2].bytes == 20);  // pure ACK
    auto data = data_segs(p->trace, p->b->at(p->client).ip);
    REQUIRE(data.size() == 1);
    CHECK(data[0].bytes == 1020);  // 20 + 1000
    CHECK(data[0].data_len == 1000);
    auto acks = pure_acks(p->trace, p->b->at(p->server).ip);
    REQUIRE(!acks.empty());
    CHECK(acks[0].bytes == 20);
}

TEST_CASE("T-01: on-wire segment sizes with window scaling, SACK and timestamps") {
    auto p = make_pair(ms(50), {{ms(10), AppAction::Kind::open}, {ms(300), AppAction::Kind::send, 1000, 0, 1}},
                       {{ms(1), AppAction::Kind::listen}},
                       {{"TCP Parameters.Maximum Segment Size", AttrValue{std::int64_t{1460}}},
                        {"TCP Parameters.Window Scaling", AttrValue{std::string("Enabled")}},
                        {"TCP Parameters.Selective ACK (SACK)", AttrValue{std::string("Enabled")}},
                        {"TCP Parameters.Timestamp.Status", AttrValue{std::string("Enabled")}}});
    REQUIRE(p->b->run(sec(3)));
    REQUIRE(p->trace.size() >= 4);
    // 20 + MSS 4 + window scale 4 + SACK-permitted 4 + timestamps 12 = 44.
    CHECK(p->trace[0].bytes == 44);
    CHECK(p->trace[1].bytes == 44);
    CHECK(p->trace[2].bytes == 32);  // pure ACK with timestamps
    auto data = data_segs(p->trace, p->b->at(p->client).ip);
    REQUIRE(data.size() == 1);
    CHECK(data[0].bytes == 1032);  // 20 + 12 + 1000
}

TEST_CASE("the segment header converts to an RFC 793/1323/2018 header through netaddr") {
    SegFields f;
    f.src_port = 1024;
    f.dest_port = 80;
    f.seq = 1000;
    f.ack = 2000;
    f.flags = flag::ack | flag::psh;
    f.rcv_win = 8760;
    f.data_len = 100;
    f.set_option(opt::window_scale);
    f.window_scale = 4;
    f.set_option(opt::timestamps);
    f.ts_value = 7;
    f.ts_echo = 9;
    f.set_option(opt::sack);
    f.sack = {SackBlock{5000, 6000}, SackBlock{7000, 8000}};
    const netaddr::TcpHeader h = rfc_header(f);
    auto wire = h.encode(netaddr::TcpOptionLayout::word_aligned);
    REQUIRE(wire);
    auto back = netaddr::TcpHeader::decode(*wire);
    REQUIRE(back);
    CHECK(back->seq == 1000);
    CHECK(back->ack == 2000);
    CHECK(back->window == 8760);
    CHECK(back->options.window_scale == 4);
    REQUIRE(back->options.timestamps.has_value());
    CHECK(back->options.timestamps->value == 7);
    CHECK(back->options.timestamps->echo_reply == 9);
    REQUIRE(back->options.sack.size() == 2);
    CHECK(back->options.sack[0].left == 5000);
    CHECK(back->options.sack[1].right == 8000);
    const SegFields round = seg_from_rfc(*back, 100);
    CHECK(round.seq == f.seq);
    CHECK(round.sack == f.sack);
    CHECK(round.option(opt::timestamps));
    CHECK(round.data_len == 100);
    // Our own accounting: 20 + 12 (timestamps) + 2 + 2*8 (SACK) + 4 (window scale).
    CHECK(segment_header_bytes(f) == 20 + 12 + 2 + 16 + 4);
}

TEST_CASE("T-04: delayed ACKs sit on a fixed grid") {
    SECTION("clock based, a lone segment arriving at 0.73 is acknowledged at 0.8") {
        auto p = make_pair(ms(50), {{ms(10), AppAction::Kind::open}, {ms(680), AppAction::Kind::send, 100, 0, 1}},
                           {{ms(1), AppAction::Kind::listen}},
                           {{"TCP Parameters.Delayed ACK Mechanism", AttrValue{std::string("Clock Based")}}});
        REQUIRE(p->b->run(sec(3)));
        auto acks = pure_acks(p->trace, p->b->at(p->server).ip);
        REQUIRE(acks.size() == 1);
        CHECK(acks[0].time == ms(800));
    }
    SECTION("a segment arriving just after a tick waits a full period") {
        auto p = make_pair(ms(50),
                           {{ms(10), AppAction::Kind::open},
                            {SimTime::from_ps(750'000'500'000), AppAction::Kind::send, 100, 0, 1}},
                           {{ms(1), AppAction::Kind::listen}},
                           {{"TCP Parameters.Delayed ACK Mechanism", AttrValue{std::string("Clock Based")}}});
        REQUIRE(p->b->run(sec(3)));
        auto acks = pure_acks(p->trace, p->b->at(p->server).ip);
        REQUIRE(acks.size() == 1);
        CHECK(acks[0].time == sec(1.0));
    }
    SECTION("segment/clock based with Maximum ACK Segments 2 acknowledges on the second segment") {
        auto p = make_pair(ms(50), {{ms(10), AppAction::Kind::open}, {ms(300), AppAction::Kind::send, 100, 0, 2}},
                           {{ms(1), AppAction::Kind::listen}});
        REQUIRE(p->b->run(sec(3)));
        auto acks = pure_acks(p->trace, p->b->at(p->server).ip);
        REQUIRE(acks.size() == 1);
        CHECK(acks[0].time == ms(350));  // immediate, no delay
    }
}

// MEASURED (finding T7, Nagle half). The reference arms and writes the Nagle send-delay
// stopwatch inside `tcp_snd_data_size` (`tcp_conn_v3.pr.c:5290-5316`), not in the delay-statistics
// block at `:4426-4482`: it starts the clock on the branch that blocks a sub-MSS segment
// (`:5299-5300`) and writes it on the branch that RELEASES a sub-MSS segment (`:5310-5316`). Both
// sit under the sub-MSS case, because the full-segment case was settled above at `:5271-5274` and
// silly-window avoidance already returned zero at `:5249-5256`. An MSS-sized segment leaving in
// the middle of a Nagle wait is therefore not a Nagle release and does not stop the clock.
//
// Ours armed on its own condition at the end of the send loop and wrote at the next event during
// which the send buffer shrank for ANY reason, which is the window half's trigger. This separates
// them: 100 bytes go out at 0.300, a second 100 is blocked at 0.310, and the 1900 queued at 0.320
// lets a full 1460-byte segment out at once -- a shrink, but not a Nagle release.
TEST_CASE("T7: a full segment leaving mid-wait does not stop the Nagle stopwatch") {
    ScenarioOpts o;
    o.delay = ms(50);
    o.client_actions = {{ms(10), AppAction::Kind::open},
                        {ms(300), AppAction::Kind::send, 100, 0, 1},
                        {ms(310), AppAction::Kind::send, 100, 0, 1},
                        {ms(320), AppAction::Kind::send, 100, 0, 19}};
    o.server_actions = {{ms(1), AppAction::Kind::listen}};
    o.client_attrs = {{"TCP Parameters.Maximum Segment Size", AttrValue{std::int64_t{1460}}},
                      {"TCP Parameters.Nagle Algorithm", AttrValue{std::string("Enabled")}}};
    o.server_attrs = {{"TCP Parameters.Maximum Segment Size", AttrValue{std::int64_t{1460}}},
                      {"TCP Parameters.Maximum ACK Delay", AttrValue{0.0}}};
    auto s = make_scenario(o);
    REQUIRE(s->b->run(sec(3)));
    CHECK(s->b->net().errors().empty());

    // 100 out at 0.300 (nothing outstanding, so Nagle allows it); the 100 queued at 0.310 blocked;
    // a full 1460 at 0.320 as soon as there is a segment's worth; the 540-byte remainder released
    // at 0.420 by the acknowledgement of that segment.
    auto data = data_segs_from(*s, true);
    REQUIRE(data.size() == 3);
    CHECK(data[0].data_len == 100);
    CHECK(data[1].data_len == 1460);
    CHECK(data[2].data_len == 540);
    CHECK(data[0].time.seconds() == Catch::Approx(0.300));
    CHECK(data[1].time.seconds() == Catch::Approx(0.320));
    CHECK(data[2].time.seconds() == Catch::Approx(0.420));

    // One sample, 0.420 - 0.310: the clock runs from the send Nagle blocked to the release of the
    // small segment, straight through the full-MSS send at 0.320.
    const auto v = s->b->stat(s->client, "TCP Connection.Send Delay (Nagle's) (sec)", 1);
    REQUIRE(v.size() == 1);
    CHECK(v[0].value == Catch::Approx(0.110));
    CHECK(v[0].time.seconds() == Catch::Approx(0.420));
}

// MEASURED (finding T8). The reference resets `tcp_segments_rcvd_without_sending_ack` only in the
// data-bearing branch of `tcp_seg_send_ext` (`tcp_conn_v3.pr.c:3386`, inside the `else` of
// `if (data_pk_ptr == OPC_NIL)` at `:3369`). The branch above it cancels a pending delayed-ACK
// timer for any segment carrying the ACK flag (`:3336-3339`) but touches no counter, so a pure
// ACK leaves the count where it was. An out-of-order arrival produces exactly such an ACK,
// immediately and outside the delayed-ACK scheduler (`:4242`), because `ack_needed` is only ever
// raised when RCV.NXT advanced (`:3927`, `:3950`, `:4091`, `:4304`) and `tcp_ack_schedule` returns
// at once when it is false (`:5583`). Ours reset the counter for every ACK-bearing segment, so
// that duplicate ACK restarted the `Segment/Clock Based` count and the next in-order segment was
// delayed to the clock instead of being acknowledged at once.
//
// Four 1000-byte segments leave together; segment 2 is held 30 ms and segment 3 a full second, so
// the receiver sees 1 (in order), 4 (out of order, with a hole still at 3 after it) and then 2.
TEST_CASE("T8: an out-of-order arrival does not restart the delayed-ACK segment count") {
    ScenarioOpts o;
    o.delay = ms(50);
    o.client_actions = {{ms(10), AppAction::Kind::open}, {ms(300), AppAction::Kind::send, 1000, 0, 4}};
    o.server_actions = {{ms(1), AppAction::Kind::listen}};
    o.client_attrs = {{"TCP Parameters.Maximum Segment Size", AttrValue{std::int64_t{1000}}},
                      {"TCP Parameters.Initial Sequence Number", AttrValue{std::int64_t{0}}},
                      {"TCP Parameters.Slow-Start Initial Count", AttrValue{std::int64_t{4}}},
                      {"TCP Parameters.Receive Buffer", AttrValue{std::int64_t{65535}}}};
    o.server_attrs = {{"TCP Parameters.Maximum Segment Size", AttrValue{std::int64_t{1000}}},
                      {"TCP Parameters.Initial Sequence Number", AttrValue{std::int64_t{0}}},
                      {"TCP Parameters.Delayed ACK Mechanism", AttrValue{std::string("Segment/Clock Based")}},
                      {"TCP Parameters.Maximum ACK Segments", AttrValue{std::string("2")}},
                      {"TCP Parameters.Maximum ACK Delay", AttrValue{0.2}},
                      {"TCP Parameters.Receive Buffer", AttrValue{std::int64_t{65535}}}};
    auto s = make_scenario(o);
    const ObjId client_ip = s->client_ip;
    s->b->ip()->extra_delay = [client_ip](ObjId from, const SegFields& f) {
        if (from != client_ip || f.data_len == 0) return SimTime{};
        if (f.seq == 1001u) return ms(30);   // segment 2 arrives after segment 4
        if (f.seq == 2001u) return ms(1000);  // segment 3 keeps the hole open
        return SimTime{};
    };
    REQUIRE(s->b->run(sec(5)));
    CHECK(s->b->net().errors().empty());

    // Segments 1 and 4 arrive at 0.350, segment 2 at 0.380, segment 3 at 1.350.
    auto acks = pure_acks_from(*s, false);
    // Segment 1 puts the count at 1 and arms the timer; segment 4 is answered immediately and
    // leaves the count alone; segment 2 takes it to 2, which is `Maximum ACK Segments`, so it is
    // acknowledged at once rather than on the next 0.2 s tick.
    SimTime at_2001 = SimTime::max();
    for (const SegRecord& r : acks)
        if (r.ack == 2001u && r.time < at_2001) at_2001 = r.time;
    REQUIRE(at_2001 != SimTime::max());
    CHECK(at_2001.seconds() == Catch::Approx(0.380));
}

TEST_CASE("T-05: Nagle coalesces small sends into one segment per round trip") {
    const SimTime d = ms(50);
    std::vector<AppAction> client{{ms(10), AppAction::Kind::open}};
    for (int i = 0; i < 20; ++i)
        client.push_back({ms(300 + i), AppAction::Kind::send, 100, 0, 1});
    SECTION("Nagle enabled") {
        auto p = make_pair(d, client, {{ms(1), AppAction::Kind::listen}},
                           {{"TCP Parameters.Nagle Algorithm", AttrValue{std::string("Enabled")}},
                            {"TCP Parameters.Maximum Segment Size", AttrValue{std::int64_t{1460}}}});
        REQUIRE(p->b->run(sec(5)));
        auto data = data_segs(p->trace, p->b->at(p->client).ip);
        // The first 100-byte send goes out at once, the rest coalesce.
        REQUIRE(data.size() >= 2);
        CHECK(data[0].data_len == 100);
        CHECK(data[0].time == ms(300));
        CHECK(data[1].data_len > 100);
        CHECK(data.size() <= 4);
        CHECK(p->b->stat_count(p->client, "TCP Connection.Send Delay (Nagle's) (sec)", 1) > 0);
    }
    SECTION("Nagle disabled") {
        auto p = make_pair(d, client, {{ms(1), AppAction::Kind::listen}},
                           {{"TCP Parameters.Maximum Segment Size", AttrValue{std::int64_t{1460}}}});
        REQUIRE(p->b->run(sec(5)));
        auto data = data_segs(p->trace, p->b->at(p->client).ip);
        CHECK(data.size() == 20);
        for (const SegRecord& r : data) CHECK(r.data_len == 100);
        CHECK(p->b->stat_count(p->client, "TCP Connection.Send Delay (Nagle's) (sec)", 1) == 0);
    }
}

TEST_CASE("T-07: with threshold 0 the advertised window is the receive buffer") {
    auto p = make_pair(ms(50),
                       {{ms(10), AppAction::Kind::open}, {ms(300), AppAction::Kind::send, 1000, 0, 3}},
                       {{ms(1), AppAction::Kind::listen}}, {}, /*server_receives=*/false);
    REQUIRE(p->b->run(sec(3)));
    auto acks = pure_acks(p->trace, p->b->at(p->server).ip);
    REQUIRE(!acks.empty());
    for (const SegRecord& r : acks) CHECK(r.win == 8760);
}

TEST_CASE("T-08: receiver silly-window avoidance with threshold 0.5") {
    auto p = make_pair(ms(50),
                       {{ms(10), AppAction::Kind::open}, {ms(300), AppAction::Kind::send, 1000, 0, 2}},
                       {{ms(1), AppAction::Kind::listen}},
                       {{"TCP Parameters.Receive Buffer Usage Threshold", AttrValue{0.5}},
                        {"TCP Parameters.Maximum Segment Size", AttrValue{std::int64_t{1460}}}},
                       /*server_receives=*/false);
    REQUIRE(p->b->run(sec(3)));
    auto acks = pure_acks(p->trace, p->b->at(p->server).ip);
    REQUIRE(!acks.empty());
    // 2000 bytes held, limit = floor(8760*0.5) = 4380, free = 8760 - (2000 mod 4380) = 6760.
    CHECK(acks.back().win == 6760);
}

TEST_CASE("T-18: window scaling negotiation and the scaled window field") {
    auto p = make_pair(ms(50), {{ms(10), AppAction::Kind::open}, {ms(300), AppAction::Kind::send, 1000, 0, 1}},
                       {{ms(1), AppAction::Kind::listen}},
                       {{"TCP Parameters.Window Scaling", AttrValue{std::string("Enabled")}},
                        {"TCP Parameters.Receive Buffer", AttrValue{std::int64_t{1'000'000}}},
                        {"TCP Parameters.Maximum Segment Size", AttrValue{std::int64_t{1460}}}});
    REQUIRE(p->b->run(sec(3)));
    REQUIRE(p->trace.size() >= 3);
    // The SYN advertises the unscaled window, clamped to 65535.
    CHECK(p->trace[0].win == 65535);
    auto acks = pure_acks(p->trace, p->b->at(p->server).ip);
    REQUIRE(!acks.empty());
    // The smallest shift with 65535 << s >= 1000000 is 4, so the field carries RCV.WND >> 4.
    CHECK(acks[0].win == 1'000'000u >> 4);
}

TEST_CASE("window scaling disabled truncates a large receive buffer to 65535") {
    auto p = make_pair(ms(50), {{ms(10), AppAction::Kind::open}, {ms(300), AppAction::Kind::send, 1000, 0, 1}},
                       {{ms(1), AppAction::Kind::listen}},
                       {{"TCP Parameters.Receive Buffer", AttrValue{std::int64_t{1'000'000}}},
                        {"TCP Parameters.Maximum Segment Size", AttrValue{std::int64_t{1460}}}});
    REQUIRE(p->b->run(sec(3)));
    auto acks = pure_acks(p->trace, p->b->at(p->server).ip);
    REQUIRE(!acks.empty());
    CHECK(acks[0].win == 65535);
}

TEST_CASE("T-19: timestamps are carried on every segment once negotiated") {
    auto p = make_pair(ms(50), {{ms(10), AppAction::Kind::open}, {ms(300), AppAction::Kind::send, 1000, 0, 1}},
                       {{ms(1), AppAction::Kind::listen}},
                       {{"TCP Parameters.Timestamp.Status", AttrValue{std::string("Enabled")}},
                        {"TCP Parameters.Maximum Segment Size", AttrValue{std::int64_t{1460}}}});
    REQUIRE(p->b->run(sec(3)));
    auto acks = pure_acks(p->trace, p->b->at(p->client).ip);
    REQUIRE(!acks.empty());
    CHECK(acks[0].bytes == 32);  // 20 + 12
    auto data = data_segs(p->trace, p->b->at(p->client).ip);
    REQUIRE(!data.empty());
    CHECK(data[0].bytes == 1032);
}

TEST_CASE("T-31/T-32: MSS auto-assignment and receive-buffer adjustment") {
    SECTION("auto-assigned MSS from a 1500-byte MTU with the default receive buffer") {
        auto p = make_pair(ms(50), {{ms(10), AppAction::Kind::open}}, {{ms(1), AppAction::Kind::listen}},
                           {{"TCP Parameters.Receive Buffer", AttrValue{std::string("Default")}}},
                           true, {{"first interface mtu", AttrValue{std::int64_t{1500}}}});
        REQUIRE(p->b->run(sec(3)));
        REQUIRE(p->trace.size() >= 2);
        // The SYN advertises min(4*MSS, 65535) = 5840 with MSS 1460.
        CHECK(p->trace[0].win == 5840);
        CHECK(p->trace[0].bytes == 24);
    }
    SECTION("an MTU of 4470 gives an MSS of 4430") {
        auto p = make_pair(ms(50), {{ms(10), AppAction::Kind::open}}, {{ms(1), AppAction::Kind::listen}},
                           {{"TCP Parameters.Receive Buffer", AttrValue{std::string("Default")}}},
                           true, {{"first interface mtu", AttrValue{std::int64_t{4470}}}});
        REQUIRE(p->b->run(sec(3)));
        REQUIRE(p->trace.size() >= 2);
        CHECK(p->trace[0].win == 4430 * 4);
    }
    SECTION("Solaris and Windows buffer adjustment round the buffer to MSS multiples") {
        auto solaris = make_pair(ms(50), {{ms(10), AppAction::Kind::open}, {ms(300), AppAction::Kind::send, 100, 0, 1}},
                                 {{ms(1), AppAction::Kind::listen}},
                                 {{"TCP Parameters.Receive Buffer", AttrValue{std::int64_t{10000}}},
                                  {"TCP Parameters.Receive Buffer Adjustment", AttrValue{std::string("Solaris Based")}},
                                  {"TCP Parameters.Maximum Segment Size", AttrValue{std::int64_t{1460}}}});
        REQUIRE(solaris->b->run(sec(3)));
        auto acks = pure_acks(solaris->trace, solaris->b->at(solaris->server).ip);
        REQUIRE(!acks.empty());
        CHECK(acks[0].win == 10220);  // 7 * 1460
        auto windows = make_pair(ms(50), {{ms(10), AppAction::Kind::open}, {ms(300), AppAction::Kind::send, 100, 0, 1}},
                                 {{ms(1), AppAction::Kind::listen}},
                                 {{"TCP Parameters.Receive Buffer", AttrValue{std::int64_t{10000}}},
                                  {"TCP Parameters.Receive Buffer Adjustment", AttrValue{std::string("Windows Based")}},
                                  {"TCP Parameters.Maximum Segment Size", AttrValue{std::int64_t{1460}}}});
        REQUIRE(windows->b->run(sec(3)));
        auto wacks = pure_acks(windows->trace, windows->b->at(windows->server).ip);
        REQUIRE(!wacks.empty());
        CHECK(wacks[0].win == 11680);  // 8 * 1460 (an even multiple)
    }
}

TEST_CASE("T-06: sender silly-window avoidance") {
    // The receiver advertises 2000 bytes; with MSS 1460 and 3000 bytes queued the sender emits
    // 1460, then waits for an ACK instead of sending the remaining 540 bytes.
    auto p = make_pair(ms(50),
                       {{ms(10), AppAction::Kind::open}, {ms(300), AppAction::Kind::send, 3000, 0, 1}},
                       {{ms(1), AppAction::Kind::listen}},
                       {{"TCP Parameters.Maximum Segment Size", AttrValue{std::int64_t{1460}}},
                        {"TCP Parameters.Receive Buffer", AttrValue{std::int64_t{2000}}},
                        {"TCP Parameters.Slow-Start Initial Count", AttrValue{std::int64_t{4}}}});
    REQUIRE(p->b->run(sec(3)));
    auto data = data_segs(p->trace, p->b->at(p->client).ip);
    REQUIRE(data.size() == 3);
    CHECK(data[0].data_len == 1460);
    CHECK(data[0].time == ms(300));
    // 540 bytes would fit the window but 1540 bytes are waiting, so the sender holds them back
    // until an acknowledgement opens a full MSS again.
    CHECK(data[1].time > ms(300));
    CHECK(data[1].data_len == 1460);
    CHECK(data[2].data_len == 80);
}

// The number of slow-timer ticks the reference counts between two times (section 5.5).
int ticks_between(double base, double now_s, double g) {
    const int next_after_base = static_cast<int>(std::ceil(base / g));
    const int prev_before_now = static_cast<int>(std::floor(now_s / g));
    if (next_after_base - prev_before_now > 0) return 0;
    if (prev_before_now == next_after_base) return 1;
    return prev_before_now - next_after_base + 1;
}

TEST_CASE("T-19: timestamps carry the peer's clock and quantise the RTT samples") {
    // Clock tick 500 ms on both sides: the sender's timestamp value is floor((now - start)/0.5),
    // the receiver echoes it, and the measurement starts at `echo * tick + connection start`.
    const double start = 0.01, tick = 0.5;
    const std::vector<std::pair<std::string, AttrValue>> attrs{
        {"TCP Parameters.Timestamp.Status", AttrValue{std::string("Enabled")}},
        {"TCP Parameters.Timestamp.Clock Tick (ms)", AttrValue{std::int64_t{500}}},
        {"TCP Parameters.Maximum Segment Size", AttrValue{std::int64_t{1000}}}};

    SECTION("Timer Granularity = Not Used: the sample is the raw difference from the echoed start") {
        // This pins the echo arithmetic alone: the sample is the true round trip plus the part of
        // the send time the clock tick rounded away.
        ScenarioOpts o;
        o.delay = ms(50);
        o.client_actions = {{ms(10), AppAction::Kind::open},
                            {sec(1.2), AppAction::Kind::send, 100, 0, 1},
                            {sec(2.2), AppAction::Kind::send, 100, 0, 1}};
        o.server_actions = {{ms(1), AppAction::Kind::listen}};
        o.client_attrs = attrs;
        o.client_attrs.push_back({"TCP Parameters.Timer Granularity", AttrValue{std::string("Not Used")}});
        o.server_attrs = attrs;
        o.server_attrs.push_back({"TCP Parameters.Maximum ACK Delay", AttrValue{0.0}});
        auto s = make_scenario(o);
        REQUIRE(s->b->run(sec(5)));
        CHECK(s->b->net().errors().empty());
        auto srtt = s->b->stat(s->client, "TCP Connection.Segment Round Trip Time (sec)", 1);
        REQUIRE(srtt.size() == 2);
        const double rtt1 = (1.3 - start) - std::floor((1.2 - start) / tick) * tick;
        const double rtt2 = (2.3 - start) - std::floor((2.2 - start) / tick) * tick;
        const double e1 = 1.5 + 0.125 * (rtt1 - 1.5);
        const double e2 = e1 + 0.125 * (rtt2 - e1);
        CHECK(std::abs(srtt[0].value - e1) < 1e-9);
        CHECK(std::abs(srtt[1].value - e2) < 1e-9);
        auto data = data_segs_from(*s, true);
        REQUIRE(data.size() == 2);
        CHECK(data[0].bytes == 20 + 12 + 100);
    }

    SECTION("Timer Granularity in use: a timestamped sample is quantised like every other") {
        // The reference model has a single measurement function: the elapsed time between the
        // measurement start (here the echoed clock value) and the arrival is always counted in
        // slow-timer ticks, so the sample is a multiple of the granularity.
        const double g = 0.5;
        ScenarioOpts o;
        o.delay = ms(550);
        o.client_actions = {{ms(10), AppAction::Kind::open},
                            {sec(1.2), AppAction::Kind::send, 100, 0, 1},
                            {sec(2.4), AppAction::Kind::send, 100, 0, 1}};
        o.server_actions = {{ms(1), AppAction::Kind::listen}};
        o.client_attrs = attrs;
        o.client_attrs.push_back({"TCP Parameters.Timer Granularity", AttrValue{g}});
        o.server_attrs = attrs;
        o.server_attrs.push_back({"TCP Parameters.Maximum ACK Delay", AttrValue{0.0}});
        auto s = make_scenario(o);
        REQUIRE(s->b->run(sec(8)));
        CHECK(s->b->net().errors().empty());
        auto srtt = s->b->stat(s->client, "TCP Connection.Segment Round Trip Time (sec)", 1);
        REQUIRE(srtt.size() == 2);
        // Send 1.2 -> echo 2 -> start 1.01, arrival 2.3: 2 ticks -> 1.0 s.
        // Send 2.4 -> echo 4 -> start 2.01, arrival 3.5: 3 ticks -> 1.5 s.
        const double rtt1 = ticks_between(2 * tick + start, 2.3, g) * g;
        const double rtt2 = ticks_between(4 * tick + start, 3.5, g) * g;
        CHECK(rtt1 == 1.0);
        CHECK(rtt2 == 1.5);
        const double e1 = 1.5 + 0.125 * (rtt1 - 1.5);
        const double e2 = e1 + 0.125 * (rtt2 - e1);
        CHECK(std::abs(srtt[0].value - e1) < 1e-9);
        CHECK(std::abs(srtt[1].value - e2) < 1e-9);
    }
}

TEST_CASE("PUSH marks an application packet boundary and URG sets the urgent pointer") {
    ScenarioOpts o;
    o.delay = ms(50);
    o.client_actions = {{ms(10), AppAction::Kind::open},
                        {ms(300), AppAction::Kind::send, 1000, 0, 1},
                        {ms(500), AppAction::Kind::send, 200, TCPC_OPT_URG, 1}};
    o.server_actions = {{ms(1), AppAction::Kind::listen}};
    o.client_attrs = {{"TCP Parameters.Maximum Segment Size", AttrValue{std::int64_t{1000}}}};
    o.server_attrs = {{"TCP Parameters.Maximum SegmentSize", AttrValue{std::int64_t{1000}}}};
    o.server_attrs = {{"TCP Parameters.Maximum Segment Size", AttrValue{std::int64_t{1000}}},
                      {"TCP Parameters.Maximum ACK Delay", AttrValue{0.0}}};
    auto s = make_scenario(o);
    REQUIRE(s->b->run(sec(3)));
    CHECK(s->b->net().errors().empty());
    auto data = data_segs_from(*s, true);
    REQUIRE(data.size() == 2);
    // Both segments empty the unsent buffer, so both carry PUSH; only the second is urgent.
    CHECK(has_flags(data[0], flag::psh));
    CHECK_FALSE(has_flags(data[0], flag::urg));
    CHECK(has_flags(data[1], flag::psh | flag::urg));
    // Both packets reach the application, the urgent one with the urgent flag in its indication.
    CHECK(s->rx_packets.load() == 2);
    CHECK(s->rx_bytes.load() == 1200);
}

// MEASURED (finding T13). The reference's sender assigns the raw state variable --
// `tcp_seg_fd_ptr->urgent_pointer = snd_up` (`tcp_conn_v3.pr.c:3409`), with `snd_up` declared
// "sequence number of last byte of urgent data" (`:483`) and set to `snd_nxt + unsent - 1`
// (`:3179`) -- and its receiver reads the field straight back as a sequence number
// (`seg_up = pk_fd_ptr->urgent_pointer`, `:3827`, compared with `tcp_seq_gt (seg_up, rcv_up)`,
// `:3829`). The field is therefore absolute at both ends, not the offset from SEG.SEQ that the
// packet format's own comment in `tcp_seg_v2.pk.m` documents. A high ISS separates the two
// readings by more than any offset an MSS-sized segment could hold.
TEST_CASE("T13: the urgent pointer carries an absolute sequence number") {
    ScenarioOpts o;
    o.delay = ms(50);
    o.client_actions = {{ms(10), AppAction::Kind::open},
                        {ms(300), AppAction::Kind::send, 1000, 0, 1},
                        {ms(500), AppAction::Kind::send, 200, TCPC_OPT_URG, 1}};
    o.server_actions = {{ms(1), AppAction::Kind::listen}};
    o.client_attrs = {{"TCP Parameters.Maximum Segment Size", AttrValue{std::int64_t{1000}}},
                      {"TCP Parameters.Initial Sequence Number", AttrValue{std::int64_t{0x20000000}}}};
    o.server_attrs = {{"TCP Parameters.Maximum Segment Size", AttrValue{std::int64_t{1000}}},
                      {"TCP Parameters.Maximum ACK Delay", AttrValue{0.0}}};
    auto s = make_scenario(o);
    REQUIRE(s->b->run(sec(3)));
    CHECK(s->b->net().errors().empty());
    auto data = data_segs_from(*s, true);
    REQUIRE(data.size() == 2);
    CHECK_FALSE(has_flags(data[0], flag::urg));
    REQUIRE(has_flags(data[1], flag::urg));
    // The ISS is 0x20000000, so the first data byte is 0x20000001; the urgent send's 200 bytes
    // start at 0x20000001 + 1000 and its last byte is 0x20000001 + 1199.
    CHECK(data[1].seq == 0x20000000u + 1001u);
    CHECK(data[1].urgent_pointer == 0x20000000u + 1200u);
    CHECK(data[1].urgent_pointer == data[1].seq + data[1].data_len - 1);
    // A segment with no urgent data writes nothing into the field.
    CHECK(data[0].urgent_pointer == 0u);
    // The receiver still recognises the urgent data and hands both packets up.
    CHECK(s->rx_packets.load() == 2);
    CHECK(s->rx_bytes.load() == 1200);
}

TEST_CASE("a segment larger than the receiver's MSS is split at the negotiated MSS") {
    ScenarioOpts o;
    o.delay = ms(50);
    o.client_actions = {{ms(10), AppAction::Kind::open}, {ms(300), AppAction::Kind::send, 3000, 0, 1}};
    o.server_actions = {{ms(1), AppAction::Kind::listen}};
    o.client_attrs = {{"TCP Parameters.Maximum Segment Size", AttrValue{std::int64_t{1460}}},
                      {"TCP Parameters.Slow-Start Initial Count", AttrValue{std::int64_t{4}}}};
    // The receiver announces a smaller MSS, so the negotiated value is the minimum of the two.
    o.server_attrs = {{"TCP Parameters.Maximum Segment Size", AttrValue{std::int64_t{536}}},
                      {"TCP Parameters.Maximum ACK Delay", AttrValue{0.0}}};
    auto s = make_scenario(o);
    REQUIRE(s->b->run(sec(5)));
    CHECK(s->b->net().errors().empty());
    auto data = data_segs_from(*s, true);
    REQUIRE(data.size() >= 6);
    for (std::size_t i = 0; i + 1 < data.size(); ++i) CHECK(data[i].data_len <= 536);
    CHECK(s->rx_bytes.load() == 3000);
    CHECK(s->rx_packets.load() == 1);  // one application packet, reassembled from six segments
}

TEST_CASE("Send FIN with Data lets the FIN ride on the last data segment") {
    // Nagle holds the second and third small send until the first is acknowledged, so the CLOSE
    // arrives while data is still waiting: with the piggyback enabled the held data and the FIN
    // leave in one segment, otherwise the FIN is a segment of its own.
    const auto run = [](bool piggyback) {
        ScenarioOpts o;
        o.delay = ms(50);
        o.client_actions = {{ms(10), AppAction::Kind::open},
                            {ms(300), AppAction::Kind::send, 100, 0, 3},
                            {ms(310), AppAction::Kind::close}};
        o.server_actions = {{ms(1), AppAction::Kind::listen}};
        o.client_attrs = {{"TCP Parameters.Maximum Segment Size", AttrValue{std::int64_t{1460}}},
                          {"TCP Parameters.Nagle Algorithm", AttrValue{std::string("Enabled")}}};
        if (piggyback)
            o.client_attrs.push_back(
                {"TCP Parameters.Acceleration.Send FIN with Data", AttrValue{std::string("Enabled")}});
        o.server_attrs = {{"TCP Parameters.Maximum ACK Delay", AttrValue{0.0}}};
        auto s = make_scenario(o);
        REQUIRE(s->b->run(sec(30)));
        CHECK(s->b->net().errors().empty());
        return s;
    };
    auto with_piggyback = run(true);
    auto without = run(false);

    auto piggy_segs = segs_from(*with_piggyback, true);
    auto fin_with_data = filter(piggy_segs, [](const SegRecord& r) { return has_flags(r, flag::fin) && r.data_len > 1; });
    REQUIRE(fin_with_data.size() == 1);
    CHECK(fin_with_data[0].data_len == 201);  // 200 bytes of data plus the FIN
    CHECK(fin_with_data[0].time == ms(400));
    CHECK(with_piggyback->rx_bytes.load() == 300);

    auto plain_segs = segs_from(*without, true);
    auto plain_fins = filter(plain_segs, [](const SegRecord& r) { return has_flags(r, flag::fin); });
    REQUIRE(!plain_fins.empty());
    CHECK(plain_fins[0].data_len == 1);  // the FIN alone
    CHECK(without->rx_bytes.load() == 300);
}

TEST_CASE("T6: PUSH on a retransmission follows the reference's two rules") {
    // Reference: the timeout path (`tcp_conn_v3.pr.c:2628-2645`) pushes a short segment, and an
    // MSS-sized one only when exactly one MSS is unacknowledged and the unsent buffer is empty.
    // The retransmission-buffer path used by fast retransmit and New Reno
    // (`tcp_una_buf_process`, :4715-4718) pushes only a short segment, with no MSS-sized clause.
    const auto loss_opts = [](int packets, std::int64_t window, bool fast_retransmit) {
        ScenarioOpts o;
        o.delay = ms(50);
        o.client_actions = {{ms(10), AppAction::Kind::open}, {ms(300), AppAction::Kind::send, 1000, 0, packets}};
        o.server_actions = {{ms(1), AppAction::Kind::listen}};
        o.client_attrs = {{"TCP Parameters.Maximum Segment Size", AttrValue{std::int64_t{1000}}},
                          {"TCP Parameters.Receive Buffer", AttrValue{std::int64_t{65535}}},
                          {"TCP Parameters.Slow-Start Initial Count", AttrValue{window}},
                          {"TCP Parameters.Fast Retransmit",
                           AttrValue{std::string(fast_retransmit ? "Enabled" : "Disabled")}},
                          {"TCP Parameters.Fast Recovery",
                           AttrValue{std::string(fast_retransmit ? "Reno" : "Disabled")}}};
        o.server_attrs = {{"TCP Parameters.Maximum Segment Size", AttrValue{std::int64_t{1000}}},
                          {"TCP Parameters.Receive Buffer", AttrValue{std::int64_t{65535}}},
                          {"TCP Parameters.Maximum ACK Delay", AttrValue{0.0}}};
        return o;
    };
    const auto drop_first_data = [](std::shared_ptr<std::atomic<int>> seen, ObjId client_ip) {
        return [seen, client_ip](ObjId from, const SegFields& f) {
            if (from != client_ip || f.data_len == 0 || (f.flags & flag::syn) != 0) return false;
            return seen->fetch_add(1, std::memory_order_relaxed) == 0;
        };
    };

    SECTION("a timeout retransmission with more than one MSS outstanding is not pushed") {
        // Four segments leave at 0.300 s, so the unsent buffer is empty and 4000 bytes are
        // unacknowledged when the timeout resends the first MSS.
        auto s = make_scenario(loss_opts(4, 4, false));
        auto seen = std::make_shared<std::atomic<int>>(0);
        s->b->ip()->drop = drop_first_data(seen, s->client_ip);
        REQUIRE(s->b->run(sec(30)));
        CHECK(s->b->net().errors().empty());
        auto data = data_segs_from(*s, true);
        REQUIRE(data.size() >= 5);
        const Seq lost = data[0].seq;
        auto resends = filter(data, [lost](const SegRecord& r) { return r.seq == lost && r.time > ms(300); });
        REQUIRE(resends.size() == 1);
        CHECK(resends[0].data_len == 1000);
        CHECK_FALSE(has_flags(resends[0], flag::psh));
        CHECK(s->rx_bytes.load() == 4000);
    }
    SECTION("a timeout retransmission of the last outstanding MSS is pushed") {
        auto s = make_scenario(loss_opts(1, 4, false));
        auto seen = std::make_shared<std::atomic<int>>(0);
        s->b->ip()->drop = drop_first_data(seen, s->client_ip);
        REQUIRE(s->b->run(sec(30)));
        CHECK(s->b->net().errors().empty());
        auto data = data_segs_from(*s, true);
        REQUIRE(data.size() == 2);
        CHECK(data[1].data_len == 1000);
        CHECK(has_flags(data[1], flag::psh));  // exactly one MSS unacknowledged, nothing unsent
        CHECK(s->rx_bytes.load() == 1000);
    }
    SECTION("a fast retransmission is never pushed at MSS size") {
        // Eight segments leave at 0.300 s and the application has nothing left to send, so the
        // old `len < MSS || unsent == 0` rule would have pushed this one.
        auto s = make_scenario(loss_opts(8, 8, true));
        auto seen = std::make_shared<std::atomic<int>>(0);
        s->b->ip()->drop = drop_first_data(seen, s->client_ip);
        REQUIRE(s->b->run(sec(30)));
        CHECK(s->b->net().errors().empty());
        auto data = data_segs_from(*s, true);
        REQUIRE(data.size() >= 9);
        const Seq lost = data[0].seq;
        auto resends = filter(data, [lost](const SegRecord& r) { return r.seq == lost && r.time == ms(400); });
        REQUIRE(resends.size() == 1);  // the third duplicate ACK retransmits one round trip later
        CHECK(resends[0].data_len == 1000);
        CHECK_FALSE(has_flags(resends[0], flag::psh));
        CHECK(s->rx_bytes.load() == 8000);
    }
}

TEST_CASE("T5: Per-Send Nagle tests a snapshot taken before the send pass") {
    // Reference: `tcp_snd_data_process` (`tcp_conn_v3.pr.c:4370`) computes
    // `unacked_data_exist_before_send_started` once per event, before the send loop, and the
    // `Per-Send` ("Enabled_Optimized") branch of the small-segment test (:5287-5294) reads that
    // snapshot; only `Enabled_RFC` tests the live `snd_nxt > snd_una`. Evaluating it per segment
    // makes Per-Send behave like Enabled_RFC, because the burst's own first segment makes the
    // live condition true for its successors.
    //
    // The application queues 1100 bytes while the handshake is still in flight, so the send pass
    // that runs on entry to ESTABLISHED has one full MSS and a 100-byte tail to place and the
    // connection is idle when it starts.
    const auto run = [](const char* nagle) {
        ScenarioOpts o;
        o.delay = ms(50);
        o.client_actions = {{ms(10), AppAction::Kind::open},
                            {ms(50), AppAction::Kind::send, 1000, 0, 1},
                            {ms(60), AppAction::Kind::send, 100, 0, 1}};
        o.server_actions = {{ms(1), AppAction::Kind::listen}};
        o.client_attrs = {{"TCP Parameters.Maximum Segment Size", AttrValue{std::int64_t{1000}}},
                          {"TCP Parameters.Nagle Algorithm", AttrValue{std::string(nagle)}}};
        o.server_attrs = {{"TCP Parameters.Maximum Segment Size", AttrValue{std::int64_t{1000}}},
                          {"TCP Parameters.Maximum ACK Delay", AttrValue{0.0}}};
        auto s = make_scenario(o);
        REQUIRE(s->b->run(sec(3)));
        CHECK(s->b->net().errors().empty());
        return s;
    };

    auto per_send = run("Per-Send");
    auto data = data_segs_from(*per_send, true);
    // Both segments leave in the same pass at 0.110 s: the snapshot says the connection was idle.
    REQUIRE(data.size() == 2);
    CHECK(data[0].data_len == 1000);
    CHECK(data[0].time == ms(110));
    CHECK(data[1].data_len == 100);
    CHECK(data[1].time.seconds() == 0.110);
    CHECK(per_send->rx_bytes.load() == 1100);

    // `Enabled` (the RFC form) does hold the tail back, which is what Per-Send must not do - the
    // two modes have to differ here or the attribute means nothing.
    auto rfc = run("Enabled");
    auto rfc_data = data_segs_from(*rfc, true);
    REQUIRE(rfc_data.size() == 2);
    CHECK(rfc_data[0].time == ms(110));
    CHECK(rfc_data[1].data_len == 100);
    CHECK(rfc_data[1].time.seconds() == 0.210);
}

// One bulk QUIC transfer on picoquic's own simulated link, against picoquic itself run natively
// on that link (the oracle, ~/netlab-oracles/picoquic/quic_dumbbell.c; its numbers are
// sim/validation/reference/quic-dumbbell/picoquic.ref). And the same transfer on the TCP
// dumbbell's link, for the comparison with our TCP (sim/docs/quic.md, "Oracle").
#include <catch2/catch_test_macros.hpp>

#include <cmath>
#include <cstdio>
#include <fstream>
#include <map>
#include <sstream>
#include <string>

#include "harness.hpp"

using namespace netlab;
using namespace netlab::quic;
using namespace netlab::quic::testing;

namespace {

struct Bulk {
    double goodput_bps = 0;
    std::uint64_t rx_total = 0, dropped = 0, client_dgrams = 0, server_dgrams = 0;
    std::uint64_t retrans = 0, spurious = 0, losses = 0, bytes_lost = 0, cwin = 0, srtt = 0, rtt_min = 0;
    double t_ready = 0, t_first_byte = 0;
    std::uint64_t client_wire = 0, server_wire = 0;
    std::string prefix;
};

// The oracle's run: the client opens at `start` and offers more than the link can carry until
// `stop`; goodput is the stream bytes the server received in [t0, t1).
// The 16 bytes our client's stream starts with (the message header, quic.cpp ev_send_fill):
// its length and its key, (module objid << 32) | 1, little-endian. Given to the oracle as
// --prefix, they make the two runs' datagrams comparable byte for byte.
std::string header_hex(std::uint64_t len, ObjId quic_module) {
    const std::uint64_t key = (static_cast<std::uint64_t>(quic_module) << 32) | 1u;
    std::string out;
    char b[3];
    for (std::uint64_t v : {len, key})
        for (int i = 0; i < 8; ++i) {
            std::snprintf(b, sizeof b, "%02x", static_cast<unsigned>((v >> (8 * i)) & 0xff));
            out += b;
        }
    return out;
}
constexpr std::uint64_t kBulkBytes = 1'000'000'000;  // more than 10 Mbit/s carries in a minute

// `oracle_seed` >= 0 pins the endpoints' random streams as the oracle's --seed does (client
// 2S, server 2S+1) and gives the client the oracle's port, 1234 (the server's NEW_TOKEN carries
// it); otherwise both are drawn from the simulation's streams.
Bulk bulk(const std::string& cc, bool simlink, double stop, double t0, double t1, std::int64_t oracle_seed = 1,
          std::uint32_t partitions = 1, std::uint32_t threads = 1) {
    QuicNet q(process::NetworkConfig{.seed = 1, .partitions = partitions, .threads = threads});
    const auto part = [partitions](std::uint32_t i) { return static_cast<kernel::PartitionId>(i % partitions); };
    std::vector<std::pair<std::string, AttrValue>> attrs = {{std::string(kAttrCc), AttrValue{cc}},
                                                            {std::string(kAttrAlpn), AttrValue{std::string("netlab-bulk")}}};
    auto server_attrs = attrs, client_attrs = attrs;
    if (oracle_seed >= 0) {
        server_attrs.emplace_back(std::string(kAttrRandomSeed), AttrValue{std::int64_t{2 * oracle_seed + 1}});
        client_attrs.emplace_back(std::string(kAttrRandomSeed), AttrValue{std::int64_t{2 * oracle_seed}});
        client_attrs.emplace_back(std::string(kAttrPort), AttrValue{std::int64_t{1234}});
    }
    Node& server = q.add_node("server", "10.0.0.2", {act(Action::Kind::listen, SimTime::from_ms(1))}, server_attrs,
                              part(2));
    Action open = act(Action::Kind::open, sec(1));
    open.rem_addr = "10.0.0.2";
    Action send = act(Action::Kind::send, sec(1));
    send.bytes = kBulkBytes;
    Node& client = q.add_node("client", "10.0.0.1", {open, send}, client_attrs, part(0));
    LinkSpec l;
    if (simlink) {
        l.simlink = true;
        l.queue_delay_max_us = 50'000;
    }
    q.dumbbell(client, server, l, part(1));
    REQUIRE(q.net().run_until(sec(stop)));
    Bulk b;
    b.goodput_bps = rx_bytes(q.net(), server, t0, t1) * 8.0 / (t1 - t0);
    b.dropped = q.counters().drops.load();
    const QuicProcess* c = q.quic(client);
    const QuicProcess* s = q.quic(server);
    b.client_dgrams = c->datagrams_sent();
    b.server_dgrams = s->datagrams_sent();
    b.prefix = header_hex(kBulkBytes, client.quic);
    b.client_wire = c->wire_digest();
    b.server_wire = s->wire_digest();
    const auto cc_ = c->connections();
    const auto sc = s->connections();
    REQUIRE(cc_.size() == 1);
    REQUIRE(sc.size() == 1);
    b.rx_total = sc[0].bytes_received;
    b.retrans = cc_[0].retransmissions;
    b.spurious = cc_[0].spurious;
    b.losses = cc_[0].losses_found;
    b.bytes_lost = cc_[0].bytes_lost;
    b.cwin = cc_[0].cwin;
    b.srtt = cc_[0].smoothed_rtt_us;
    b.rtt_min = cc_[0].rtt_min_us;
    for (const auto& e : q.log()) {
        if (e.kind == AppEvent::Kind::established && b.t_ready == 0) b.t_ready = e.time.seconds();
    }
    if (const auto* st = q.net().local_stat(server.quic, kStatRxBytes); st != nullptr && !st->empty())
        b.t_first_byte = st->front().time.seconds();
    std::printf("quic %s %s stop %g window [%g,%g) goodput_bps %.3f rx_total %llu c2s_sent %llu dropped %llu "
                "s2c_sent %llu retrans %llu spurious %llu losses %llu bytes_lost %llu cwin %llu srtt %llu "
                "rtt_min %llu t_ready %.6f t_first_byte %.6f wire_digest client %016llx server %016llx prefix %s\n",
                simlink ? "simlink" : "frames", cc.c_str(), stop, t0, t1, b.goodput_bps,
                static_cast<unsigned long long>(b.rx_total), static_cast<unsigned long long>(b.client_dgrams),
                static_cast<unsigned long long>(b.dropped), static_cast<unsigned long long>(b.server_dgrams),
                static_cast<unsigned long long>(b.retrans), static_cast<unsigned long long>(b.spurious),
                static_cast<unsigned long long>(b.losses), static_cast<unsigned long long>(b.bytes_lost),
                static_cast<unsigned long long>(b.cwin), static_cast<unsigned long long>(b.srtt),
                static_cast<unsigned long long>(b.rtt_min), b.t_ready, b.t_first_byte,
                static_cast<unsigned long long>(b.client_wire), static_cast<unsigned long long>(b.server_wire),
                b.prefix.c_str());
    std::fflush(stdout);
    return b;
}

struct Ref {
    std::map<std::string, double> v;
    std::string prefix;
    double at(const std::string& k) const {
        const auto it = v.find(k);
        INFO(k);
        REQUIRE(it != v.end());
        return it->second;
    }
    std::uint64_t digest(const std::string& label, const char* side) const {
        return (static_cast<std::uint64_t>(at(label + "|" + side + "_wire_hi")) << 32) |
               static_cast<std::uint64_t>(at(label + "|" + side + "_wire_lo"));
    }
};

Ref load_ref() {
    const std::string path = std::string(NETLAB_QUIC_REFERENCE_DIR) + "/quic-dumbbell/picoquic.ref";
    std::ifstream in(path);
    REQUIRE(in.good());
    Ref r;
    std::string line;
    bool source = false;
    while (std::getline(in, line)) {
        if (line == "source picoquic") source = true;
        if (line.rfind("meta prefix ", 0) == 0) r.prefix = line.substr(12);
        if (line.rfind("value \"", 0) != 0) continue;
        const auto q = line.find('"', 7);
        r.v[line.substr(7, q - 7)] = std::stod(line.substr(q + 1));
    }
    CHECK(source);
    return r;
}

double rel(double ours, double theirs) { return std::abs(ours / theirs - 1); }

void against(const Bulk& b, const Ref& ref, const std::string& label) {
    INFO(label);
    // The oracle was given the bytes our stream starts with; if the harness's object ids moved,
    // the reference has to be produced again (make_ref.sh <prefix>).
    REQUIRE(b.prefix == ref.prefix);
    CHECK(b.client_wire == ref.digest(label, "client"));
    CHECK(b.server_wire == ref.digest(label, "server"));
    CHECK(b.goodput_bps == ref.at(label + "|goodput_bps"));
    CHECK(static_cast<double>(b.rx_total) == ref.at(label + "|rx_total"));
    CHECK(static_cast<double>(b.dropped) == ref.at(label + "|c2s_dropped"));
    CHECK(static_cast<double>(b.client_dgrams) == ref.at(label + "|client_datagrams"));
    CHECK(static_cast<double>(b.server_dgrams) == ref.at(label + "|server_datagrams"));
    CHECK(static_cast<double>(b.retrans) == ref.at(label + "|retrans"));
    CHECK(static_cast<double>(b.losses) == ref.at(label + "|losses"));
    CHECK(static_cast<double>(b.bytes_lost) == ref.at(label + "|bytes_lost"));
    CHECK(static_cast<double>(b.cwin) == ref.at(label + "|cwin"));
    CHECK(static_cast<double>(b.srtt) == ref.at(label + "|srtt"));
    CHECK(static_cast<double>(b.rtt_min) == ref.at(label + "|rtt_min"));
    CHECK(std::llround(b.t_ready * 1e6) == std::llround(ref.at(label + "|t_ready")));
    CHECK(std::llround(b.t_first_byte * 1e6) == std::llround(ref.at(label + "|t_first_byte")));
}

}  // namespace

TEST_CASE("QUIC on sim_link: a short bulk transfer, for exploration", "[.explore]") {
    (void)bulk("newreno", true, 3, 2, 3);
}

// The bridge adds nothing: on picoquic's own link model, with the oracle's seeds, every datagram
// of a minute's transfer - its send time, its length, every byte - is the native run's.
TEST_CASE("QUIC on sim_link is picoquic's own harness, byte for byte: newreno, cubic, bbr", "[.oracle]") {
    const Ref ref = load_ref();
    for (const char* cc : {"newreno", "cubic", "bbr"}) {
        const Bulk b = bulk(cc, true, 60, 20, 60);
        against(b, ref, std::string("q1|") + cc);
        // Against upstream picoquic unmodified - one process-wide public random state that both
        // endpoints seed and draw in turn - the run is a different draw of the same transfer.
        const std::string up = std::string("upstream|") + cc;
        std::printf("quic %s goodput ours %.1f upstream %.1f (%.4f %%) dropped ours %llu upstream %.0f\n", cc,
                    b.goodput_bps, ref.at(up + "|goodput_bps"), 100 * rel(b.goodput_bps, ref.at(up + "|goodput_bps")),
                    static_cast<unsigned long long>(b.dropped), ref.at(up + "|c2s_dropped"));
        CHECK(rel(b.goodput_bps, ref.at(up + "|goodput_bps")) < 0.002);
        CHECK(std::llround(b.t_ready * 1e6) == std::llround(ref.at(up + "|t_ready")));
    }
}

TEST_CASE("QUIC on sim_link, byte for byte with the oracle at 2 and 3 partitions on 2 and 4 threads", "[.oracle]") {
    const Ref ref = load_ref();
    for (std::uint32_t parts : {2u, 3u})
        for (std::uint32_t threads : {2u, 4u}) {
            INFO("partitions " << parts << " threads " << threads);
            against(bulk("newreno", true, 10, 2, 10, 1, parts, threads), ref, "q1|newreno|10s");
        }
}

// The TCP dumbbell's link (sim/modules/tcp/tests/dumbbell.cpp): 10 Mbit/s counted in frames
// (IP + PPP overhead on every packet), a 50-frame FIFO, 1 ms + 20 ms. Our TCP's figures on the
// same link are in sim/docs/quic.md, "QUIC and TCP on one link".
TEST_CASE("QUIC on the TCP dumbbell's link: newreno, cubic, bbr", "[.oracle]") {
    for (const char* cc : {"newreno", "cubic", "bbr"}) {
        INFO(cc);
        const Bulk b = bulk(cc, false, 60, 20, 60, -1);
        // A full QUIC datagram is 1440 bytes, ~1405 of them stream data, on a 1470-byte frame:
        // the link carries at most ~9.56 Mbit/s of it.
        CHECK(b.goodput_bps > 9.0e6);
        CHECK(b.goodput_bps < 9.6e6);
    }
}

// Determinism of the embedding (issue #298): a handshake and a transfer are byte-identical
// across two runs, and across partitionings and thread counts. "Byte-identical" is measured,
// not inferred: each endpoint folds the send time and every byte of every datagram it sends into
// a digest (QuicProcess::wire_digest), and the datagrams are encrypted under keys drawn from the
// endpoints' own random streams, so two runs agree on both digests only if every random byte,
// every datagram and every send time agree.
#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <sstream>
#include <string>
#include <tuple>
#include <vector>

#include "harness.hpp"

using namespace netlab;
using namespace netlab::quic;
using namespace netlab::quic::testing;

namespace {

struct Outcome {
    std::string results;  // every statistic sample of every module
    std::string apps;     // what the applications saw
    std::uint64_t client_wire = 0, server_wire = 0;
    std::uint64_t client_dgrams = 0, server_dgrams = 0, drops = 0;
    bool operator==(const Outcome&) const = default;
};

std::string app_digest(std::vector<AppEvent> log) {
    std::stable_sort(log.begin(), log.end(), [](const AppEvent& a, const AppEvent& b) {
        return std::tie(a.time, a.module, a.kind, a.conn, a.command) <
               std::tie(b.time, b.module, b.kind, b.conn, b.command);
    });
    std::ostringstream out;
    for (const auto& e : log)
        out << e.time.ps() << " " << e.module << " " << static_cast<int>(e.kind) << " " << e.conn << " " << e.bits
            << " " << e.command << " " << e.error << "\n";
    return out.str();
}

// Client and server in partitions 0 and 2, the router in 1 (modulo the count); 1 ms and 20 ms
// streams between them are the cross-partition lookahead. 2.5 s of a cubic bulk transfer through
// the 50-frame FIFO - slow start overflows it, so loss recovery is in the run - then a close.
Outcome run(std::uint32_t partitions, std::uint32_t threads, std::uint64_t seed = 11) {
    QuicNet q(process::NetworkConfig{.seed = seed, .partitions = partitions, .threads = threads});
    const auto part = [partitions](std::uint32_t i) { return static_cast<kernel::PartitionId>(i % partitions); };
    Node& server = q.add_node("server", "10.0.0.2", {act(Action::Kind::listen, SimTime::from_ms(1))},
                              {{std::string(kAttrCc), AttrValue{std::string("cubic")}}}, part(2));
    Action open = act(Action::Kind::open, sec(0.5));
    open.rem_addr = "10.0.0.2";
    Action send = act(Action::Kind::send, sec(0.5));
    send.bytes = 1200;
    send.count = 2000;
    Action close = act(Action::Kind::close, sec(2.5));
    Node& client = q.add_node("client", "10.0.0.1", {open, send, close},
                              {{std::string(kAttrCc), AttrValue{std::string("cubic")}}}, part(0));
    q.dumbbell(client, server, LinkSpec{}, part(1));
    REQUIRE(q.net().run_until(sec(3)));
    Outcome o;
    o.results = results_digest(q.net());
    o.apps = app_digest(q.log());
    o.client_wire = q.quic(client)->wire_digest();
    o.server_wire = q.quic(server)->wire_digest();
    o.client_dgrams = q.quic(client)->datagrams_sent();
    o.server_dgrams = q.quic(server)->datagrams_sent();
    o.drops = q.counters().drops.load();
    return o;
}

}  // namespace

TEST_CASE("QUIC: a handshake and a transfer are byte-identical across two runs") {
    const Outcome a = run(1, 1), b = run(1, 1);
    CHECK(a.client_dgrams > 1000);
    CHECK(a.drops > 0);  // loss recovery is part of what is compared
    CHECK(a.apps.find(" 5 ") != std::string::npos);  // messages were delivered
    CHECK(a.client_wire == b.client_wire);
    CHECK(a.server_wire == b.server_wire);
    CHECK(a.results == b.results);
    CHECK(a == b);
    // ... and a different seed is a different run: the digests are not constants.
    const Outcome c = run(1, 1, 12);
    CHECK(c.client_wire != a.client_wire);
}

TEST_CASE("QUIC: a handshake and a transfer are byte-identical across partitions and threads") {
    const Outcome ref = run(1, 1);
    for (std::uint32_t parts : {1u, 2u, 3u})
        for (std::uint32_t threads : {1u, 2u, 4u, 8u}) {
            if (threads > parts && parts == 1 && threads > 1) continue;  // one partition runs on one thread
            INFO("partitions " << parts << " threads " << threads);
            const Outcome o = run(parts, threads);
            CHECK(o.client_wire == ref.client_wire);
            CHECK(o.server_wire == ref.server_wire);
            CHECK(o.results == ref.results);
            CHECK(o.apps == ref.apps);
            CHECK(o == ref);
        }
}

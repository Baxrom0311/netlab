// A QUIC handshake and a transfer between two nodes, application to application, over the udp
// module and the bottleneck router; the refusals; every congestion algorithm asked for.
#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <string>
#include <vector>

#include "endpoint.hpp"
#include "harness.hpp"

using namespace netlab;
using namespace netlab::quic;
using namespace netlab::quic::testing;

namespace {
std::vector<AppEvent> of(const std::vector<AppEvent>& log, const std::string& module, AppEvent::Kind k) {
    std::vector<AppEvent> out;
    for (const auto& e : log)
        if (e.kind == k && e.module.find(module) != std::string::npos) out.push_back(e);
    return out;
}

struct Pair {
    QuicNet q;
    Node* client = nullptr;
    Node* server = nullptr;
    Pair(std::vector<Action> client_actions, const std::string& cc = "newreno",
         std::vector<std::pair<std::string, AttrValue>> client_attrs = {})
        : q(process::NetworkConfig{.seed = 7}) {
        server = &q.add_node("server", "10.0.0.2", {act(Action::Kind::listen, SimTime::from_ms(1))},
                             {{std::string(kAttrCc), AttrValue{cc}}});
        client_attrs.emplace_back(std::string(kAttrCc), AttrValue{cc});
        client = &q.add_node("client", "10.0.0.1", std::move(client_actions), client_attrs);
        LinkSpec l;
        q.dumbbell(*client, *server, l);
    }
};
}  // namespace

TEST_CASE("a QUIC handshake and a transfer, application to application, over udp") {
    Action open = act(Action::Kind::open, sec(1));
    open.rem_addr = "10.0.0.2";
    Action send = act(Action::Kind::send, sec(1));
    send.bytes = 1000;
    send.count = 10;
    Action close = act(Action::Kind::close, sec(2));
    Pair p({open, send, close});
    REQUIRE(p.q.net().run_until(sec(4)));
    const auto& log = p.q.log();

    const auto opened = of(log, "client", AppEvent::Kind::opened);
    REQUIRE(opened.size() == 1);
    const auto est = of(log, "client", AppEvent::Kind::established);
    REQUIRE(est.size() == 1);
    // One round trip of the path (2 x 21 ms) plus the handshake's serialisation; picoquic's
    // client is ready when it has the server's Handshake flight.
    CHECK(est[0].time > sec(1.042));
    CHECK(est[0].time < sec(1.1));
    CHECK(of(log, "server", AppEvent::Kind::accepted).size() == 1);

    const auto msgs = of(log, "server", AppEvent::Kind::message);
    REQUIRE(msgs.size() == 10);
    for (std::size_t i = 0; i < msgs.size(); ++i) {
        CHECK(msgs[i].bits == 8000);
        CHECK(msgs[i].command == static_cast<std::int64_t>(i));  // the very packets, in order
    }
    CHECK(of(log, "client", AppEvent::Kind::closed).size() == 1);
    CHECK(of(log, "server", AppEvent::Kind::closed).size() == 1);
    CHECK(message_board(p.q.net()).size() == 0);

    const QuicProcess* c = p.q.quic(*p.client);
    const QuicProcess* s = p.q.quic(*p.server);
    REQUIRE(c != nullptr);
    REQUIRE(s != nullptr);
    CHECK(c->datagrams_sent() > 0);
    CHECK(s->datagrams_received() == c->datagrams_sent());  // nothing lost on an empty link
    const auto conns = c->connections();
    REQUIRE(conns.size() == 1);
    CHECK(conns[0].bytes_sent == 10000);
    CHECK(s->connections()[0].bytes_received == 10000);
}

TEST_CASE("QUIC refuses by name what this embedding does not support") {
    SECTION("0-RTT, migration, multipath and datagrams asked for by an open") {
        std::vector<Action> acts;
        for (int i = 0; i < 4; ++i) {
            Action a = act(Action::Kind::open, sec(1 + 0.1 * i));
            a.rem_addr = "10.0.0.2";
            a.zero_rtt = i == 0;
            a.migration = i == 1;
            a.multipath = i == 2;
            a.datagrams = i == 3;
            acts.push_back(a);
        }
        Pair p(acts);
        REQUIRE(p.q.net().run_until(sec(2)));
        const auto refused = of(p.q.log(), "client", AppEvent::Kind::refused);
        REQUIRE(refused.size() == 4);
        CHECK(refused[0].text.find(std::string(kRefuse0Rtt)) != std::string::npos);
        CHECK(refused[1].text.find(std::string(kRefuseMigration)) != std::string::npos);
        CHECK(refused[2].text.find(std::string(kRefuseMultipath)) != std::string::npos);
        CHECK(refused[3].text.find(std::string(kRefuseDatagrams)) != std::string::npos);
        CHECK(p.q.quic(*p.client)->refused() == 4);
        CHECK(p.q.quic(*p.client)->datagrams_sent() == 0);
    }
    SECTION("a module attribute asking for multipath refuses every open of that module") {
        Action a = act(Action::Kind::open, sec(1));
        a.rem_addr = "10.0.0.2";
        Pair p({a}, "newreno", {{std::string(kAttrMultipath), AttrValue{std::string("Enabled")}}});
        REQUIRE(p.q.net().run_until(sec(2)));
        const auto refused = of(p.q.log(), "client", AppEvent::Kind::refused);
        REQUIRE(refused.size() == 1);
        CHECK(refused[0].text.find(std::string(kRefuseMultipath)) != std::string::npos);
        CHECK(p.q.quic(*p.client)->refused() == 2);  // the attribute at init, the open
    }
}

TEST_CASE("QUIC: newreno, cubic and bbr from picoquic's own all carry a transfer") {
    const auto algos = detail::Endpoint::algorithms();
    for (const char* cc : {"newreno", "cubic", "bbr", "bbr1"}) {
        INFO(cc);
        REQUIRE(std::find(algos.begin(), algos.end(), cc) != algos.end());
        Action open = act(Action::Kind::open, sec(1));
        open.rem_addr = "10.0.0.2";
        Action send = act(Action::Kind::send, sec(1));
        send.bytes = 1'000'000;  // 1 MB, through the 50-frame FIFO
        Pair p({open, send}, cc);
        REQUIRE(p.q.net().run_until(sec(5)));
        CHECK(p.q.quic(*p.client)->congestion_control() == cc);
        const auto msgs = of(p.q.log(), "server", AppEvent::Kind::message);
        REQUIRE(msgs.size() == 1);
        CHECK(msgs[0].bits == 8'000'000);
    }
}

// QUIC under the apps module's TPAL: an application names "quic" as its session's protocol and
// its packets travel over a QUIC connection (TpalQuicTransport), the way they travel over UDP or
// Direct Delivery. The application is the apps module's own TPAL test application
// (sim/modules/apps/tests/testapp.hpp): a client that sends one 1000-byte request and a server
// that answers it with 200 bytes.
#include <catch2/catch_test_macros.hpp>

#include <memory>
#include <string>

#include "harness.hpp"
#include "netlab/apps/tpal.hpp"
#include "netlab/quic/tpal_quic.hpp"
#include "testapp.hpp"

using namespace netlab;
using namespace netlab::quic;
using namespace netlab::quic::testing;

namespace {

apps::tpal::TpalRoot* tpal_root(Network& net, ObjId tpal_module) {
    process::ProcessorModule* m = net.module(tpal_module);
    return m == nullptr ? nullptr : dynamic_cast<apps::tpal::TpalRoot*>(m->process(m->root()));
}

struct TpalRun {
    std::shared_ptr<apps::AppsEnv> env = std::make_shared<apps::AppsEnv>();
    std::unique_ptr<QuicNet> q;
    Node* client = nullptr;
    Node* server = nullptr;
    TpalQuicTransport* client_tr = nullptr;
    TpalQuicTransport* server_tr = nullptr;

    explicit TpalRun(std::uint32_t partitions = 1, std::uint32_t threads = 1) {
        q = std::make_unique<QuicNet>(process::NetworkConfig{.seed = 5, .partitions = partitions, .threads = threads},
                                      env);
        apps::testing::register_test_app(q->net());
        const auto part = [partitions](std::uint32_t i) { return static_cast<kernel::PartitionId>(i % partitions); };
        const AttrValue quic{std::string("quic")};
        server = &q->add_tpal_node("server", "10.0.0.2", "test_app",
                                   {{"Role", AttrValue{std::string("server")}}, {"Protocol", quic}}, {}, part(2));
        client = &q->add_tpal_node("client", "10.0.0.1", "test_app",
                                   {{"Role", AttrValue{std::string("client")}},
                                    {"Peer", AttrValue{std::string("server")}},
                                    {"Protocol", quic},
                                    {"Sessions", AttrValue{std::int64_t{2}}}},
                                   {}, part(0));
        q->dumbbell(*client, *server, LinkSpec{}, part(1));
        auto book = std::make_shared<TpalQuicTransport::AddressBook>(
            TpalQuicTransport::AddressBook{{"client", "10.0.0.1"}, {"server", "10.0.0.2"}});
        for (auto [n, tr] : {std::pair{client, &client_tr}, std::pair{server, &server_tr}}) {
            auto t = std::make_unique<TpalQuicTransport>(book);
            *tr = t.get();
            apps::tpal::TpalRoot* root = tpal_root(q->net(), n->tpal);
            REQUIRE(root != nullptr);
            root->attach_transport(std::move(t));
        }
        REQUIRE(q->net().run_until(sec(3)));
    }
    std::vector<process::Sample> stat(ObjId m, const std::string& name) const {
        if (const auto* s = q->net().local_stat(m, name)) return *s;
        return {};
    }
};

}  // namespace

TEST_CASE("QUIC under TPAL: an application's request and response travel over QUIC connections") {
    TpalRun r;
    for (const auto& e : r.q->net().errors()) UNSCOPED_INFO(e.message);
    CHECK(r.q->net().errors().empty());
    CHECK(r.client_tr->connections_opened() == 2);  // one per active session
    CHECK(r.client_tr->unknown_peers() == 0);

    // The client's sessions are open for TPAL at once (CONF_OPEN at 1 s), like UDP's.
    const auto cev = r.stat(r.client->app, "Test.Event");
    REQUIRE(cev.size() >= 2);
    CHECK(cev[0].value == apps::tpal::kEvConfOpen);
    CHECK(cev[0].time == sec(1));

    // Each 1000-byte request reaches the server after the handshake's round trip (2 x 21 ms)
    // and one more one-way trip, each 200-byte answer one more after that.
    const auto got = r.stat(r.server->app, "Test.Received (bytes)");
    REQUIRE(got.size() == 2);
    for (const auto& g : got) {
        CHECK(g.value == 1000);
        CHECK(g.time > sec(1.063));
        CHECK(g.time < sec(1.08));
    }
    const auto resp = r.stat(r.client->app, "Test.Received (bytes)");
    REQUIRE(resp.size() == 2);
    for (const auto& g : resp) CHECK(g.value == 200);
    const auto rtt = r.stat(r.client->app, "Test.Response Time (sec)");
    REQUIRE(rtt.size() == 2);
    for (const auto& t : rtt) {
        CHECK(t.value > 0.084);
        CHECK(t.value < 0.11);
    }
    // TPAL's own session statistics name the transport.
    CHECK(!r.stat(r.server->tpal, "QUIC.Session Delay (sec)").empty());
    // The server's application saw its passive session adopt each client session.
    const auto sev = r.stat(r.server->app, "Test.Event");
    REQUIRE(!sev.empty());
    CHECK(sev[0].value == apps::tpal::kEvIndOpen);
    CHECK(message_board(r.q->net()).size() == 0);
}

TEST_CASE("QUIC under TPAL: results identical across partitions and threads") {
    const std::string ref = results_digest(TpalRun(1, 1).q->net());
    for (std::uint32_t parts : {2u, 3u})
        for (std::uint32_t threads : {1u, 4u}) {
            INFO("partitions " << parts << " threads " << threads);
            CHECK(results_digest(TpalRun(parts, threads).q->net()) == ref);
        }
}

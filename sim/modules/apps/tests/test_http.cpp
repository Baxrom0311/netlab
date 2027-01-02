// HTTP: the page model, connection reuse, pipelining, the HTTP 1.0 connection limit, page
// abandonment and server repeats - acceptance tests 22 to 25 of spec 19.
#include <algorithm>

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>
#include <vector>

#include "appnet.hpp"
#include "netlab/apps/common.hpp"
#include "netlab/packet/format.hpp"
#include "netlab/packet/ici.hpp"

using namespace netlab;
using namespace netlab::apps;
using namespace netlab::apps::testing;
using Catch::Matchers::WithinAbs;

namespace {

AppDefinition http_app(std::string name, int version, std::string page_interarrival,
                       std::vector<HttpPageRow> pages, int max_connections = 4, int pipelined = -1) {
    AppDefinition d;
    d.name = std::move(name);
    d.kind = AppKind::Http;
    d.http.version = version;
    d.http.page_interarrival = std::move(page_interarrival);
    d.http.pages = std::move(pages);
    d.http.max_connections = max_connections;
    d.http.pipelined_requests = pipelined;
    d.http.initial_repeat_probability = 1.0;
    d.http.pages_per_server = "constant (0)";
    d.symbolic_server = d.http.pages.empty() ? "HTTP Server" : d.http.pages.front().location;
    return d;
}

HttpPageRow page_row(std::string size, std::string count, std::string location = "HTTP Server") {
    HttpPageRow r;
    r.object_size = std::move(size);
    r.number_of_objects = std::move(count);
    r.location = std::move(location);
    return r;
}

Options http_options(AppDefinition app, double duration = -1) {
    Options o;
    o.apps = {app};
    ProfileDef p = one_app_profile("P", app.name, "constant (100)", "constant (0)");
    if (duration > 0) p.apps[0].duration = "constant (" + std::to_string(duration) + ")";
    o.profiles = {p};
    o.client_profiles = {"P"};
    o.services = {ServiceRow{"All Services", true, 1000000, 0.0}};
    o.segment_bits = 1e7;  // one packet per object, so the counts are easy to read
    return o;
}

}  // namespace

TEST_CASE("HTTP 1.1 light browsing: header plus one inline object on one connection", "[http]") {
    // acceptance test 22
    AppDefinition app = http_app("web", 1, "constant (100)",
                                 {page_row("constant (500)", "constant (1)"),
                                  page_row("constant (300)", "constant (1)")});
    app.http.max_idle_period = "constant (10)";
    AppScenario sc(http_options(app, 50));
    sc.run(300);
    CHECK(sc.net().errors().empty());

    // two requests of 350 bytes (the header object and the inline object)
    const auto sent = sc.values(sc.client.app, "Client Http.Traffic Sent (bytes/sec)", 0);
    int requests = 0;
    for (double v : sent)
        if (v > 0) {
            CHECK(v == 350);
            ++requests;
        }
    CHECK(requests == 2);

    // the two objects came back
    const auto recv = sc.values(sc.client.app, "Client Http.Traffic Received (bytes/sec)", 0);
    int header = 0, object = 0;
    for (double v : recv) {
        if (v == 500) ++header;
        if (v == 300) ++object;
    }
    CHECK(header == 1);
    CHECK(object == 1);

    CHECK(sc.values(sc.client.app, "Client Http.Downloaded Objects", 0).size() == 2);
    // P12: and it is LOCAL only. `gna_http_cli.pr.c:1179-1181` registers it `OPC_STAT_LOCAL`, and
    // the global block at `:1188-1197` carries the four traffic series plus
    // `HTTP.Object Response Time (seconds)` and nothing else.
    {
        const auto keys = sc.net().global_stat_keys();
        const auto named = [&keys](std::string_view n) {
            return std::any_of(keys.begin(), keys.end(),
                               [n](const auto& k) { return k.first == n; });
        };
        CHECK_FALSE(named("HTTP.Downloaded Objects"));
        CHECK(named("HTTP.Object Response Time (seconds)"));
    }
    const auto pages = sc.values(sc.client.app, "Client Http.Downloaded Pages", 0);
    REQUIRE(pages.size() == 1);
    CHECK(pages[0] == 1);
    const auto prt = sc.stat(sc.client.app, "Client Http.Page Response Time (seconds)", 0);
    REQUIRE(prt.size() == 1);
    CHECK(prt[0].value > 0.0);
    CHECK(prt[0].value < 0.01);  // two round trips of 1 ms plus the server time
    CHECK(sc.global("HTTP.Page Response Time (seconds)").size() == 1);
    CHECK(sc.values(sc.client.app, "Client Http.User Cancelled Connections", 0).empty());

    // only one connection was used: the server saw exactly one session open
    const auto load = sc.values(sc.server.app, "Server Performance.Load (tasks/sec)");
    REQUIRE(!load.empty());
    CHECK(load[0] == 1);
    for (double v : load) CHECK(v <= 1);
}

TEST_CASE("HTTP 1.0 opens at most Max Connections sessions per server", "[http]") {
    // acceptance test 23
    AppDefinition app = http_app("web", 0, "constant (100)",
                                 {page_row("constant (500)", "constant (1)"),
                                  page_row("constant (1000)", "constant (7)")},
                                 4);
    app.http.max_idle_period = "None";
    Options o = http_options(app, 50);
    o.services = {ServiceRow{"All Services", true, 10000, 0.0}};  // 0.1 s per object: overlap
    // Four connections opened in one instant: see `SpacedDelivery` in appnet.hpp.
    o.transport = kProtoSpaced;
    AppScenario sc(o);
    sc.run(300);
    CHECK(sc.net().errors().empty());
    // 1 header object + 7 inline objects, each on its own connection
    CHECK(sc.values(sc.client.app, "Client Http.Downloaded Objects", 0).size() == 8);
    const auto load = sc.values(sc.server.app, "Server Performance.Load (tasks/sec)");
    REQUIRE(!load.empty());
    double peak = 0;
    for (double v : load) peak = std::max(peak, v);
    CHECK(peak <= 4);
    CHECK(peak == 4);
    const auto pages = sc.values(sc.client.app, "Client Http.Downloaded Pages", 0);
    REQUIRE(pages.size() == 1);
}

TEST_CASE("a page that starts while the previous one is downloading cancels it", "[http]") {
    // acceptance test 24
    AppDefinition app = http_app("web", 1, "constant (0.5)",
                                 {page_row("constant (500)", "constant (1)"),
                                  page_row("constant (100000)", "constant (4)")});
    Options o = http_options(app, 3);
    o.services = {ServiceRow{"All Services", true, 10000, 0.0}};  // 10 s per 100000-byte object
    AppScenario sc(o);
    sc.run(300);
    // pages start at t = 100, 100.5, ... 103 (the application ends at 103): each of the first
    // six is abandoned when the next one starts, and only the last one ever completes
    const auto cancelled = sc.values(sc.client.app, "Client Http.User Cancelled Connections", 0);
    CHECK(cancelled.size() == 6);
    for (double v : cancelled) CHECK(v == 1);
    const auto pages = sc.stat(sc.client.app, "Client Http.Page Response Time (seconds)", 0);
    REQUIRE(pages.size() == 1);
    CHECK(pages[0].value > 10.0);  // four 100000-byte objects at 10000 bytes/s
    CHECK(sc.values(sc.client.app, "Client Http.Downloaded Pages", 0).size() == 1);
}

TEST_CASE("Pages Per Server keeps the following pages on the same server", "[http]") {
    // acceptance test 25
    AppDefinition app = http_app("web", 1, "constant (1)", {page_row("constant (500)", "constant (1)")});
    app.http.initial_repeat_probability = 1.0;  // symbol `None`
    app.http.pages_per_server = "constant (3)";
    Options o = http_options(app, 3.5);
    o.server_weights = {10, 10};
    AppScenario sc(o);
    sc.run(300);
    CHECK(sc.net().errors().empty());
    // four pages in total (t = 100, 101, 102, 103), all to the same server
    const auto pages = sc.values(sc.client.app, "Client Http.Downloaded Pages", 0);
    REQUIRE(pages.size() == 4);
    const auto a = sc.values(sc.servers[0].app, "Server Http.Traffic Received (packets/sec)", 0);
    const auto b = sc.values(sc.servers[1].app, "Server Http.Traffic Received (packets/sec)", 0);
    int ca = 0, cb = 0;
    for (double v : a)
        if (v > 0) ++ca;
    for (double v : b)
        if (v > 0) ++cb;
    INFO("server A " << ca << " server B " << cb);
    CHECK(((ca == 4 && cb == 0) || (ca == 0 && cb == 4)));
}

TEST_CASE("HTTP 1.1 pipelining requests only N objects at a time", "[http]") {
    AppDefinition app = http_app("web", 1, "constant (100)",
                                 {page_row("constant (500)", "constant (1)"),
                                  page_row("constant (1000)", "constant (5)")},
                                 4, 2);
    AppScenario sc(http_options(app, 50));
    sc.run(300);
    CHECK(sc.net().errors().empty());
    // all five inline objects plus the header arrive, in batches of two
    CHECK(sc.values(sc.client.app, "Client Http.Downloaded Objects", 0).size() == 6);
    const auto pages = sc.values(sc.client.app, "Client Http.Downloaded Pages", 0);
    REQUIRE(pages.size() == 1);
    // one connection only (HTTP 1.1 reuse)
    const auto load = sc.values(sc.server.app, "Server Performance.Load (tasks/sec)");
    for (double v : load) CHECK(v <= 1);
    // The batching itself: the 350-byte requests leave in groups, a batch only once the
    // previous one is back, so the groups are separated by a round trip. Without this the
    // assertions above are identical whether the limit is honoured or ignored.
    std::vector<double> request_times;
    for (const auto& s : sc.stat(sc.client.app, "Client Http.Traffic Sent (bytes/sec)", 0))
        if (s.value == 350) request_times.push_back(s.time.seconds());
    std::vector<int> groups;
    for (std::size_t i = 0; i < request_times.size(); ++i) {
        if (i == 0 || request_times[i] - request_times[i - 1] > 1e-6)
            groups.push_back(1);
        else
            ++groups.back();
    }
    CHECK(groups == std::vector<int>{1, 2, 2, 1});  // header, then 2 + 2 + 1
}

TEST_CASE("an inline object whose drawn size is zero is requested as two bytes", "[http][p11]") {
    // Finding P11. `gna_http_mgr.pr.c:621-625` floors every entry of the inline send list at
    // 2.0 bytes ("make sure it's greater then 0"); our generic packet floor is one byte, so a
    // zero-sized object came back one byte short. The header row (row 0) has no such floor in
    // the reference, so it is left at its drawn size here too.
    AppDefinition app = http_app("web", 1, "constant (100)",
                                 {page_row("constant (500)", "constant (1)"),
                                  page_row("constant (0)", "constant (1)")});
    AppScenario sc(http_options(app, 50));
    sc.run(300);
    CHECK(sc.net().errors().empty());
    // header (500 bytes) plus the one zero-sized inline object
    const auto got = sc.values(sc.client.app, "Client Http.Traffic Received (bytes/sec)", 0);
    std::vector<double> sizes;
    for (double v : got)
        if (v > 0) sizes.push_back(v);
    REQUIRE(sizes.size() == 2);
    CHECK(sizes[0] == 500.0);
    CHECK(sizes[1] == 2.0);  // 1.0 without the floor
}

TEST_CASE("Client Http.Object Response Time is one series per object group", "[http][p7]") {
    // Finding P7. `gna_http_cli.pr.c:953-980` reads the responded object's group name out of the
    // packet, builds "<profile> / <application> [<group>]" when it is not "Not Used", and looks
    // that annotation up in a hash table kept in the APPLICATION MODULE's memory, registering a
    // fresh `Client Http` / `Object Response Time (seconds)` handle the first time it sees one.
    // We registered a single handle per application and merged every group into it.
    AppDefinition app = http_app("web", 1, "constant (100)",
                                 {page_row("constant (500)", "constant (1)"),
                                  page_row("constant (300)", "constant (2)")});
    app.http.pages[1].object_group_name = "images";
    AppScenario sc(http_options(app, 50));
    sc.run(300);
    CHECK(sc.net().errors().empty());
    process::ProcessorModule* m = sc.net().module(sc.client.app);
    REQUIRE(m != nullptr);
    const auto* ungrouped =
        m->find_stat("Client Http.Object Response Time (seconds)", 0, process::StatScope::Local);
    const auto* images =
        m->find_stat("Client Http.Object Response Time (seconds)", 1, process::StatScope::Local);
    // The header row's group is Not Used, so its series keeps the plain annotation; the inline
    // row's two objects go to a second series of their own.
    REQUIRE(ungrouped != nullptr);
    CHECK(images != nullptr);  // nullptr without the fix: dimension 1 was never registered
    CHECK(ungrouped->annotation == "P / web");
    CHECK(ungrouped->samples.size() == 1);  // 3 without the fix, all merged into dimension 0
    if (images != nullptr) {
        CHECK(images->annotation == "P / web [images]");
        CHECK(images->samples.size() == 2);
    }
    // The global series is undimensioned in the reference too and still carries all three.
    CHECK(sc.global("HTTP.Object Response Time (seconds)").size() == 3);
}

TEST_CASE("Max Idle Period = None expires the persistent connection at once", "[http][p13]") {
    // Finding P13. The `Max Idle Period` symbol map in `application_config.pr.m` pairs the symbol
    // "None" with the VALUE "constant (0.0)", so the reference's model is handed a real
    // distribution whose outcome is zero and the HTTP 1.1 connection expires the instant the page
    // is over. We wrote the literal "None", `DistAttr::load` classified it as absent and
    // `page_over` read that as "never expire" -- the opposite. Only the HTTP 1.0 symbol sets it,
    // and the idle timer is 1.1-only in both, so this needs a hand-written definition to show.
    //
    // The run stops at t = 101: the first page is long over and the second starts at t = 102, so
    // what is on the wire in between is exactly the idle period's doing. (`AppScenario::run`
    // finalises the network, so a test gets one observation point, not two.)
    const auto open_sessions = [](AppScenario& sc) {
        tpal::TpalRoot* t = sc.tpal_root(sc.client);
        return t == nullptr ? std::size_t{0} : t->sessions().size();
    };
    AppDefinition app = http_app("web", 1, "constant (2)", {page_row("constant (500)", "constant (1)")});
    SECTION("None closes the connection between pages") {
        app.http.max_idle_period = "None";
        AppScenario sc(http_options(app, 5));
        sc.run(101.0);
        CHECK(sc.net().errors().empty());
        REQUIRE(sc.values(sc.client.app, "Client Http.Downloaded Pages", 0).size() == 1);
        CHECK(open_sessions(sc) == 0);  // 1 without the fix: the connection was kept for ever
    }
    SECTION("a finite idle period keeps it open, which is the contrast") {
        app.http.max_idle_period = "constant (10)";
        AppScenario sc(http_options(app, 5));
        sc.run(101.0);
        CHECK(sc.net().errors().empty());
        REQUIRE(sc.values(sc.client.app, "Client Http.Downloaded Pages", 0).size() == 1);
        CHECK(open_sessions(sc) == 1);
    }
}

TEST_CASE("P8 the idle timer is armed on the page's own connections, not on every idle one",
          "[http][p8]") {
    // Finding P8. The reference arms the HTTP 1.1 idle expiry on at most TWO sessions -- the one
    // that just finished the page and, if different, the one the header page came down
    // (`gna_http_mgr.pr.c:1843-1876`, whose second arm is guarded by
    // `header_page_session_ptr != session_ptr`) -- and the abort it schedules goes to that
    // session's own process, so it can close no other (`:992`, `:1851`, `:1873`). `page_over`
    // looped over every open non-busy connection and armed one for each, and the expiry then
    // closed every idle connection it could find.
    //
    // Three symbolic servers are the smallest page that shows it: with two, the finishing
    // connection and the header's are the only two there are, and the two behaviours coincide.
    // That is why the four shipped HTTP symbols, all single-server, see nothing.
    const auto open_sessions = [](AppScenario& sc) {
        tpal::TpalRoot* t = sc.tpal_root(sc.client);
        return t == nullptr ? std::size_t{0} : t->sessions().size();
    };
    AppDefinition app = http_app("web", 1, "constant (2)",
                                 {page_row("constant (500)", "constant (1)", "HTTP Server"),
                                  page_row("constant (500)", "constant (1)", "HTTP Server B"),
                                  page_row("constant (500)", "constant (1)", "HTTP Server C")});
    app.http.max_idle_period = "constant (1)";
    Options o = http_options(app, 5);
    o.server_weights = {1, 1, 1};
    AppScenario sc(o);
    // The two secondary symbolic names; the primary one is written by the fixture.
    write_destination_preference(sc.net(), sc.client.app, "HTTP Server B", app.name, {{"server2", 1.0}});
    write_destination_preference(sc.net(), sc.client.app, "HTTP Server C", app.name, {{"server3", 1.0}});
    // The first page starts at t = 100 and the second at t = 102; stopping at t = 101.5 leaves
    // exactly one idle period after the first page and nothing else on the wire.
    sc.run(101.5);
    CHECK(sc.net().errors().empty());
    REQUIRE(sc.values(sc.client.app, "Client Http.Downloaded Pages", 0).size() == 1);
    CHECK(sc.values(sc.client.app, "Client Http.Downloaded Objects", 0).size() == 3);
    // Three connections were opened, one per symbolic server. Two of them carried the page's end
    // -- the finishing one and the header's -- and expired one idle period later; the third was
    // never armed and is still open. Before the fix all three were armed and all three are gone.
    CHECK(open_sessions(sc) == 1);
}

// Finding U7, first half. `oms_dim_stat_support.ex.c:350` gates every dimensioned registration on
// `next_dim_index < max_dim_size`, with no exemption for any group or application type, and
// `gna_http_cli.pr.m` declares every `Client Http.*` but one with 32. Ours exempted HTTP from the
// per-kind ceiling entirely, so the 33rd HTTP application on a node opened a complete set of local
// series that the reference does not open.
TEST_CASE("u7: the 33rd HTTP application on a node gets no local Client Http series", "[http][u7]") {
    Options o;
    ProfileDef p;
    p.name = "P";
    p.start_time = "constant (100)";
    p.mode = OperationMode::Simultaneous;
    // One more application than the declared dimension, all of them HTTP on the one client node.
    for (int i = 0; i < kStatDimOther + 1; ++i) {
        const std::string name = "web" + std::to_string(i);
        // `constant (1000)` for the page interarrival: each client fetches its first page and then
        // idles, which is all that is needed for the registration to have happened.
        AppDefinition app = http_app(name, 1, "constant (1000)", {page_row("constant (500)", "constant (1)")});
        o.apps.push_back(app);
        ProfileAppRow r;
        r.name = name;
        r.start_offset = "constant (0)";
        r.repetitions = "constant (0)";
        r.duration = "constant (50)";
        p.apps.push_back(r);
    }
    o.profiles = {p};
    o.client_profiles = {"P"};
    o.services = {ServiceRow{"All Services", true, 1000000, 0.0}};
    o.segment_bits = 1e7;
    AppScenario sc(o);
    sc.run(300);
    CHECK(sc.net().errors().empty());
    process::ProcessorModule* m = sc.net().module(sc.client.app);
    REQUIRE(m != nullptr);
    // Dimension 31 is the 32nd application and is the last one the declaration allows.
    CHECK(m->find_stat("Client Http.Traffic Sent (bytes/sec)", kStatDimOther - 1, process::StatScope::Local) !=
          nullptr);
    // Dimension 32 is the 33rd. The reference's `Oms_Dim_Stat_Reg` hands back the nil handle here
    // and every write through it is discarded.
    CHECK(m->find_stat("Client Http.Traffic Sent (bytes/sec)", kStatDimOther, process::StatScope::Local) ==
          nullptr);
    CHECK(m->find_stat("Client Http.Traffic Received (bytes/sec)", kStatDimOther, process::StatScope::Local) ==
          nullptr);
    CHECK(m->find_stat("Client Http.Downloaded Objects", kStatDimOther, process::StatScope::Local) == nullptr);
    CHECK(m->find_stat("Client Http.Page Response Time (seconds)", kStatDimOther, process::StatScope::Local) ==
          nullptr);
    // FTP's own declaration is 100, so the same node's FTP applications are not affected by this
    // number at all; the per-kind counter is what keeps them apart.
    CHECK(stat_dim_limit(AppKind::Ftp) == kStatDimFtp);
    CHECK(stat_dim_limit(AppKind::Http) == kStatDimOther);
}

// Finding U7, second half. `Client Http.Object Response Time (seconds)` is the one statistic of
// that group whose record declares 150 rather than 32, and the reference keeps one descriptor --
// and so one ceiling -- per statistic NAME, so this series has a ceiling of its own. Ours counted
// annotations without any bound at all.
TEST_CASE("u7: Client Http.Object Response Time stops at 150 object groups", "[http][u7]") {
    // 150 inline rows with distinct group names, plus the page's own row whose group is Not Used:
    // 151 distinct annotations through one descriptor whose declaration is 150.
    std::vector<HttpPageRow> rows{page_row("constant (500)", "constant (1)")};
    for (int i = 0; i < kStatDimHttpObjectRt; ++i) {
        HttpPageRow r = page_row("constant (100)", "constant (1)");
        r.object_group_name = "g" + std::to_string(i);
        rows.push_back(r);
    }
    AppDefinition app = http_app("web", 1, "constant (1000)", std::move(rows));
    AppScenario sc(http_options(app, 50));
    sc.run(300);
    CHECK(sc.net().errors().empty());
    process::ProcessorModule* m = sc.net().module(sc.client.app);
    REQUIRE(m != nullptr);
    const char* name = "Client Http.Object Response Time (seconds)";
    CHECK(m->find_stat(name, kStatDimHttpObjectRt - 1, process::StatScope::Local) != nullptr);
    CHECK(m->find_stat(name, kStatDimHttpObjectRt, process::StatScope::Local) == nullptr);
    // Every object still answers, and the undimensioned global series carries all 151 samples:
    // the ceiling costs the 151st group its own series, not its measurements.
    CHECK(sc.global("HTTP.Object Response Time (seconds)").size() == kStatDimHttpObjectRt + 1);
}

// Finding K244. applications/gna_http_sess_info.ic.m declares `pkt_id` a double: the reference's
// HTTP client writes the cache packet id there (gna_http_cli.pr.c:867). Declared a 32-bit integer
// until 2027-01-02, the attribute took no double at all and no id past 2^31 - 1.
TEST_CASE("gna_http_sess_info's pkt_id is the reference's double: an id past 2^31 round-trips (K244)",
          "[http][ici][k244]") {
    namespace kp = process::kp;
    packet::FormatRegistry reg;
    register_formats(reg);
    const auto fmt = reg.find(kFmtHttpSessInfo);
    REQUIRE(fmt != nullptr);
    packet::Ici ici(fmt);
    constexpr double kId = 2147483653.0;  // 2^31 + 5, exact in a double
    REQUIRE(kp::op_ici_attr_set_dbl(ici, "pkt_id", kId));
    const auto back = kp::op_ici_attr_get_dbl(ici, "pkt_id");
    REQUIRE(back);
    CHECK(*back == kId);
}

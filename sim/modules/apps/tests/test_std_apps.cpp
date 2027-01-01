// The standard applications end to end (client, generic server, segmentation, statistics):
// acceptance tests 15 to 21d of spec 19.
#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>
#include <cmath>

#include "appnet.hpp"

using namespace netlab;
using namespace netlab::apps;
using namespace netlab::apps::testing;
using Catch::Matchers::WithinAbs;
using Catch::Matchers::WithinRel;

namespace {

Options options(std::vector<AppDefinition> apps, std::vector<ProfileDef> profiles,
                std::vector<std::string> client_profiles) {
    Options o;
    o.apps = std::move(apps);
    o.profiles = std::move(profiles);
    o.client_profiles = std::move(client_profiles);
    o.services = {ServiceRow{"All Services"}};
    return o;
}

// A profile that runs one application from t = 100 for `duration` seconds.
ProfileDef profile_for(std::string app, double duration = -1) {
    ProfileDef p = one_app_profile("P", std::move(app), "constant (100)", "constant (0)");
    if (duration > 0) p.apps[0].duration = "constant (" + std::to_string(duration) + ")";
    return p;
}

AppDefinition email_app(std::string name, std::string send_inter, std::string recv_inter, std::string size,
                        std::string send_group, std::string recv_group) {
    AppDefinition d;
    d.name = std::move(name);
    d.kind = AppKind::Email;
    d.symbolic_server = default_symbolic_server(AppKind::Email);
    d.email.send_interarrival = std::move(send_inter);
    d.email.recv_interarrival = std::move(recv_inter);
    d.email.email_size = std::move(size);
    d.email.send_group_size = std::move(send_group);
    d.email.recv_group_size = std::move(recv_group);
    return d;
}

AppDefinition http_light(std::string name) {
    AppDefinition d;
    d.name = std::move(name);
    d.kind = AppKind::Http;
    d.http.version = 1;
    d.http.page_interarrival = "exponential (720)";
    HttpPageRow row;
    row.object_size = "constant (500)";
    row.number_of_objects = "constant (1)";
    d.http.pages = {row};
    d.symbolic_server = "HTTP Server";
    return d;
}

}  // namespace

TEST_CASE("FTP get: request and response sizes, segmentation and response time", "[apps][ftp]") {
    // acceptance test 15
    Options o = options({ftp_app("ftp", "constant (360)", "constant (50000)", 1.0)}, {profile_for("ftp")}, {"P"});
    o.services = {ServiceRow{"All Services", true, 1000000, 0.0}};  // no overhead: exact timing
    AppScenario sc(o);
    sc.run(500);
    CHECK(sc.net().errors().empty());

    // one 512-byte request per client, spawned at the application start and every 360 s
    const auto sent = sc.stat(sc.client.app, "Client Ftp.Traffic Sent (bytes/sec)", 0);
    std::vector<double> request_times;
    for (const auto& s : sent)
        if (s.value > 0) {
            CHECK(s.value == 512);
            request_times.push_back(s.time.seconds());
        }
    REQUIRE(request_times.size() == 2);
    CHECK_THAT(request_times[0], WithinAbs(100.0, 1e-9));
    CHECK_THAT(request_times[1], WithinAbs(460.0, 1e-9));

    // the server answers 50000 bytes = 400000 bits, segmented at 64000 bits into 7 packets
    const auto srv_pkts = sc.stat(sc.server.app, "Server Ftp.Traffic Sent (packets/sec)", 0);
    int ones = 0;
    for (const auto& s : srv_pkts)
        if (s.value == 1) ++ones;
    CHECK(ones == 14);  // 7 segments per transfer, two transfers
    const auto srv_bytes = sc.stat(sc.server.app, "Server Ftp.Traffic Sent (bytes/sec)", 0);
    int full = 0;
    for (const auto& s : srv_bytes)
        if (s.value == 50000) ++full;
    CHECK(full == 2);

    // The client's statistics are written for the reassembled file, once per transfer: the
    // segments are visible one layer down, in the session receive rate of its `tpal` module
    // (7 per transfer).
    const auto dl = sc.values(sc.client.app, "Client Ftp.Download File Size (bytes)", 0);
    REQUIRE(dl.size() == 2);
    for (double v : dl) CHECK(v == 50000);
    const auto received = sc.values(sc.client.app, "Client Ftp.Traffic Received (bytes/sec)", 0);
    int whole_files = 0;
    for (double v : received)
        if (v == 50000) ++whole_files;
    CHECK(whole_files == 2);
    int tpal_packets = 0;
    for (double v : sc.values(sc.client.tpal, "DDP.Session Receive Rate (packets)"))
        if (v == 1) ++tpal_packets;
    CHECK(tpal_packets == 16);  // 7 segments plus the CLOSE_CONFIRM, per transfer

    // Download Response Time runs from the session open to TPAL's close indication
    const auto rt = sc.stat(sc.client.app, "Client Ftp.Download Response Time (sec)", 0);
    REQUIRE(rt.size() == 2);
    // request 1 ms + server 0.05 s + 7 response segments 1 ms + close handshake 1 ms
    CHECK(rt[0].value > 0.05);
    CHECK(rt[0].value < 0.06);
    CHECK(sc.global("Ftp.Download Response Time (sec)").size() == 2);
    CHECK(sc.stat(sc.client.app, "Client Ftp.Upload Response Time (sec)", 0).empty());
    // P12: empty, but REGISTERED. `gna_ftp_cli.pr.c:570-588` registers all four of FTP's own
    // statistics in one unbranched block, so a GET-only scenario ships an `Upload Response Time`
    // vector with no samples in it rather than no vector at all -- which is what a user opening the
    // results sees. `.empty()` above cannot tell those two apart; `local_stat` can.
    CHECK(sc.net().local_stat(sc.client.app, "Client Ftp.Upload Response Time (sec)", 0) != nullptr);
}

TEST_CASE("FTP with a single segment and with Command Mix 0 (put only)", "[apps][ftp]") {
    // acceptance tests 15 (no segmentation) and 16
    {
        Options o = options({ftp_app("ftp", "constant (10000)", "constant (50000)", 1.0)}, {profile_for("ftp")},
                            {"P"});
        o.segment_bits = 400000;
        AppScenario sc(o);
        sc.run(300);
        const auto dl = sc.values(sc.client.app, "Client Ftp.Download File Size (bytes)", 0);
        REQUIRE(dl.size() == 1);
        CHECK(dl[0] == 50000);
    }
    {
        Options o = options({ftp_app("ftp", "constant (10000)", "constant (50000)", 0.0)}, {profile_for("ftp")},
                            {"P"});
        AppScenario sc(o);
        sc.run(300);
        // the request is the file, the response is 512 bytes
        const auto up = sc.values(sc.client.app, "Client Ftp.Upload File Size (bytes)", 0);
        REQUIRE(up.size() == 1);
        CHECK(up[0] == 50000);
        const auto recv = sc.values(sc.client.app, "Client Ftp.Traffic Received (bytes/sec)", 0);
        bool saw_512 = false;
        for (double v : recv)
            if (v == 512) saw_512 = true;
        CHECK(saw_512);
        const auto rt = sc.stat(sc.client.app, "Client Ftp.Upload Response Time (sec)", 0);
        REQUIRE(rt.size() == 1);
        CHECK(sc.stat(sc.client.app, "Client Ftp.Download Response Time (sec)", 0).empty());
    }
}

TEST_CASE("Email send and receive groups", "[apps][email]") {
    // acceptance test 17
    Options o = options({email_app("mail", "constant (1000)", "constant (1000)", "constant (500)", "constant (3)",
                                   "constant (3)")},
                        {profile_for("mail")}, {"P"});
    // The send group and the receive group start in one instant, each on its own session: see
    // `SpacedDelivery` in appnet.hpp.
    o.transport = kProtoSpaced;
    AppScenario sc(o);
    sc.run(300);
    CHECK(sc.net().errors().empty());

    // send group: three 500-byte mails on one session
    const auto sent = sc.values(sc.client.app, "Client Email.Traffic Sent (bytes/sec)", 0);
    int mails = 0, requests = 0;
    for (double v : sent) {
        if (v == 500) ++mails;
        if (v == 16) ++requests;  // the 16-byte receive request
    }
    CHECK(mails == 3);
    CHECK(requests == 1);

    // receive group: the server returns three 500-byte mails
    const auto recv = sc.values(sc.client.app, "Client Email.Traffic Received (bytes/sec)", 0);
    int got_500 = 0, got_16 = 0;
    for (double v : recv) {
        if (v == 500) ++got_500;
        if (v == 16) ++got_16;  // the acknowledgement of the send group
    }
    CHECK(got_500 == 3);
    CHECK(got_16 == 1);

    CHECK(sc.stat(sc.client.app, "Client Email.Upload Response Time (sec)", 0).size() == 1);
    CHECK(sc.stat(sc.client.app, "Client Email.Download Response Time (sec)", 0).size() == 1);
}

TEST_CASE("a request falling exactly on the end of the application is still spawned",
          "[apps][ftp][print][database]") {
    // The reference schedules the spawn unconditionally and then, when it lands exactly on the end
    // of the application, cancels the ending interrupt and schedules it again so that -- in its own
    // words -- "this ending interrupt occurs last". Four managers carry that block verbatim
    // (gna_ftp_mgr.pr.c:319-328, gna_email_mgr.pr.c:312-321 and :415-424, gna_print_mgr.pr.c:287-296,
    // gna_rlogin_mgr.pr.c:523-531) and gna_database_mgr.pr.c deliberately does not. We discarded the
    // ending interrupt's handle, so it was always delivered first and the boundary request was lost:
    // an interarrival that divides the application duration produced one session fewer than the
    // reference's, in every total that counts sessions. Finding P6.
    SECTION("FTP: six requests from t = 100 to t = 200 at 20 s, the last one on the boundary") {
        Options o = options({ftp_app("ftp", "constant (20)", "constant (50000)", 1.0)},
                            {profile_for("ftp", 100)}, {"P"});
        o.services = {ServiceRow{"All Services", true, 1000000, 0.0}};
        AppScenario sc(o);
        sc.run(400);
        CHECK(sc.net().errors().empty());
        std::vector<double> at;
        for (const auto& s : sc.stat(sc.client.app, "Client Ftp.Traffic Sent (bytes/sec)", 0))
            if (s.value > 0) {
                CHECK(s.value == 512);
                at.push_back(s.time.seconds());
            }
        REQUIRE(at.size() == 6);  // 100, 120, 140, 160, 180, 200 -- five before the fix
        CHECK_THAT(at.front(), WithinAbs(100.0, 1e-9));
        CHECK_THAT(at.back(), WithinAbs(200.0, 1e-9));
    }
    SECTION("Print: three jobs at 50 s over a 100 s instance") {
        AppDefinition d;
        d.name = "print";
        d.kind = AppKind::Print;
        d.symbolic_server = default_symbolic_server(AppKind::Print);
        d.print.interarrival = "constant (50)";
        d.print.file_size = "constant (3000)";
        AppScenario sc(options({d}, {profile_for("print", 100)}, {"P"}));
        sc.run(400);
        CHECK(sc.net().errors().empty());
        const auto size = sc.values(sc.client.app, "Client Print.File Size (bytes)", 0);
        CHECK(size.size() == 3);  // 100, 150, 200 -- two before the fix
    }
    SECTION("Database keeps losing it, because the reference's database manager does too") {
        // This is the arm that pins the asymmetry: gna_database_mgr.pr.c has no
        // cancel-and-reschedule block and no "occurs last" comment, and its only two op_ev_cancel
        // calls are on the data and close handles. A transaction on the boundary is lost there.
        AppDefinition d;
        d.name = "db";
        d.kind = AppKind::Database;
        d.symbolic_server = default_symbolic_server(AppKind::Database);
        d.database.transaction_mix = 1.0;
        d.database.interarrival = "constant (10)";
        d.database.size = "constant (32768)";
        Options o = options({d}, {profile_for("db", 20)}, {"P"});
        o.segment_bits = 1e6;
        AppScenario sc(o);
        sc.run(300);
        CHECK(sc.net().errors().empty());
        const auto size = sc.values(sc.client.app, "Client DB Query.Transaction Size (bytes)", 0);
        CHECK(size.size() == 2);  // 100 and 110; the one at 120 is on the boundary and is lost
    }
}

TEST_CASE("Database transactions: query and entry mixes", "[apps][database]") {
    // acceptance test 18
    auto db_app = [](double mix) {
        AppDefinition d;
        d.name = "db";
        d.kind = AppKind::Database;
        d.symbolic_server = default_symbolic_server(AppKind::Database);
        d.database.transaction_mix = mix;
        d.database.interarrival = "constant (10)";
        d.database.size = "constant (32768)";
        return d;
    };
    {
        Options o = options({db_app(1.0)}, {profile_for("db", 25)}, {"P"});
        o.segment_bits = 1e6;  // one packet per response, so one sample per transaction
        AppScenario sc(o);
        sc.run(200);
        CHECK(sc.net().errors().empty());
        // every request is 512 bytes and every response is the transaction size
        const auto sent = sc.values(sc.client.app, "Client DB Query.Traffic Sent (bytes/sec)", 0);
        int n = 0;
        for (double v : sent)
            if (v > 0) {
                CHECK(v == 512);
                ++n;
            }
        CHECK(n == 3);  // t = 100, 110, 120 (the instance ends at 125)
        const auto size = sc.values(sc.client.app, "Client DB Query.Transaction Size (bytes)", 0);
        REQUIRE(size.size() == 3);
        for (double v : size) CHECK(v == 32768);
        CHECK(sc.stat(sc.client.app, "Client DB Query.Response Time (sec)", 0).size() == 3);
        CHECK(sc.stat(sc.client.app, "Client DB Entry.Response Time (sec)", 0).empty());
        CHECK(sc.global("DB Query.Response Time (sec)").size() == 3);
    }
    {
        Options o = options({db_app(0.0)}, {profile_for("db", 25)}, {"P"});
        o.segment_bits = 1e6;
        AppScenario sc(o);
        sc.run(200);
        const auto size = sc.values(sc.client.app, "Client DB Entry.Transaction Size (bytes)", 0);
        REQUIRE(size.size() == 3);
        for (double v : size) CHECK(v == 32768);
        const auto recv = sc.values(sc.client.app, "Client DB Entry.Traffic Received (bytes/sec)", 0);
        for (double v : recv)
            if (v > 0) CHECK(v == 512);
        CHECK(sc.stat(sc.client.app, "Client DB Entry.Response Time (sec)", 0).size() == 3);
    }
}

TEST_CASE("Remote login: every command is echoed and then answered", "[apps][rlogin]") {
    // acceptance test 19
    AppDefinition d;
    d.name = "telnet";
    d.kind = AppKind::RemoteLogin;
    d.symbolic_server = default_symbolic_server(AppKind::RemoteLogin);
    d.rlogin.inter_command = "constant (10)";
    d.rlogin.terminal_traffic = "constant (60)";
    d.rlogin.host_traffic = "constant (25)";
    AppScenario sc(options({d}, {profile_for("telnet", 25)}, {"P"}));
    sc.run(200);
    CHECK(sc.net().errors().empty());
    const auto recv = sc.values(sc.client.app, "Client Remote Login.Traffic Received (bytes/sec)", 0);
    int echo = 0, host = 0;
    for (double v : recv) {
        if (v == 60) ++echo;
        if (v == 25) ++host;
    }
    CHECK(echo == 3);
    CHECK(host == 3);
    // both the echo and the host response produce a response-time sample
    CHECK(sc.stat(sc.client.app, "Client Remote Login.Response Time (sec)", 0).size() == 6);
    CHECK(sc.global("Remote Login.Response Time (sec)").size() == 6);
}

TEST_CASE("P5 the wait before the host response is charged from the echo, not from the host",
          "[apps][rlogin]") {
    // `gna_clsvr_mgr.pr.c:7232` takes `response_size` off the packet it has just serviced -- "Use
    // this response size for subsequent response packets also" -- and `:7276` divides that same
    // value by `processing_speed * 8.0`, AFTER `:7252` has resized the queued copy from
    // `list of sizes`. So a Remote Login command's host answer waits the ECHO's service time, not
    // its own. With terminal traffic at 60 bytes, host traffic at 25 and the default 1 MB/s server
    // that is 60 us rather than 25 us: a 35 us shift of every host response in the run.
    AppDefinition d;
    d.name = "telnet";
    d.kind = AppKind::RemoteLogin;
    d.symbolic_server = default_symbolic_server(AppKind::RemoteLogin);
    d.rlogin.inter_command = "constant (10)";
    d.rlogin.terminal_traffic = "constant (60)";
    d.rlogin.host_traffic = "constant (25)";
    AppScenario sc(options({d}, {profile_for("telnet", 25)}, {"P"}));
    sc.run(200);
    REQUIRE(sc.net().errors().empty());
    const auto t = sc.times(sc.client.app, "Client Remote Login.Traffic Received (bytes/sec)", 0);
    const auto v = sc.values(sc.client.app, "Client Remote Login.Traffic Received (bytes/sec)", 0);
    REQUIRE(t.size() == v.size());
    std::size_t e = v.size(), h = v.size();
    for (std::size_t i = 0; i < v.size(); ++i) {
        if (e == v.size() && v[i] == 60.0) { e = i; continue; }
        if (e != v.size() && v[i] == 25.0) { h = i; break; }
    }
    REQUIRE(e < v.size());
    REQUIRE(h < v.size());
    // The echo and its host answer leave the server back to back on the same path, so the gap
    // between their arrivals IS the service time charged for the second response: 60 bytes over a
    // 1 MB/s server, the echo's own size. Charging the host's 25 bytes gives 25 us.
    CHECK_THAT(t[h] - t[e], WithinAbs(60e-6, 1e-12));
}

TEST_CASE("Print: one file, no response, no client response time", "[apps][print]") {
    // acceptance test 20
    AppDefinition d;
    d.name = "print";
    d.kind = AppKind::Print;
    d.symbolic_server = default_symbolic_server(AppKind::Print);
    d.print.interarrival = "constant (1000)";
    d.print.file_size = "constant (3000)";
    AppScenario sc(options({d}, {profile_for("print")}, {"P"}));
    sc.run(300);
    CHECK(sc.net().errors().empty());
    const auto size = sc.values(sc.client.app, "Client Print.File Size (bytes)", 0);
    REQUIRE(size.size() == 1);
    CHECK(size[0] == 3000);
    const auto sent = sc.values(sc.client.app, "Client Print.Traffic Sent (bytes/sec)", 0);
    bool saw = false;
    for (double v : sent)
        if (v == 3000) saw = true;
    CHECK(saw);
    // the server answers only the 64-bit CLOSE_CONFIRM and sends no data
    CHECK(sc.stat(sc.server.app, "Server Print.Traffic Sent (bytes/sec)", 0).empty());
    CHECK(sc.stat(sc.client.app, "Client Print.Download Response Time (sec)", 0).empty());
    CHECK(sc.stat(sc.client.app, "Client Print.Upload Response Time (sec)", 0).empty());
}

TEST_CASE("server service time: overhead plus size / (8 x processing speed)", "[apps][server]") {
    // acceptance test 21
    Options o = options({ftp_app("ftp", "constant (10000)", "constant (50000)", 1.0)}, {profile_for("ftp")}, {"P"});
    o.services = {ServiceRow{"All Services", true, 1000000, 0.0}};
    AppScenario sc(o);
    sc.run(300);
    const auto task = sc.values(sc.server.app, "Server Ftp.Task Processing Time (sec)", 0);
    REQUIRE(task.size() == 1);
    CHECK_THAT(task[0], WithinAbs(0.05, 1e-9));  // 50000 bytes / 1e6 bytes per second
    const auto perf = sc.values(sc.server.app, "Server Performance.Task Processing Time (sec)");
    REQUIRE(perf.size() == 1);
    CHECK_THAT(perf[0], WithinAbs(0.05, 1e-9));

    // with the default overhead of 1e-6 s the service time grows by normal(1e-6, 1e-14)
    Options o2 = o;
    o2.services = {ServiceRow{"All Services", true, 1000000, 1e-6}};
    AppScenario sc2(o2);
    sc2.run(300);
    const auto task2 = sc2.values(sc2.server.app, "Server Ftp.Task Processing Time (sec)", 0);
    REQUIRE(task2.size() == 1);
    CHECK(task2[0] > 0.05);
    CHECK_THAT(task2[0], WithinAbs(0.050001, 1e-5));
}

TEST_CASE("an FTP put is served on the request size, an HTTP-style get on the response size",
          "[apps][server]") {
    Options o = options({ftp_app("ftp", "constant (10000)", "constant (50000)", 0.0)}, {profile_for("ftp")}, {"P"});
    o.services = {ServiceRow{"All Services", true, 1000000, 0.0}};
    AppScenario sc(o);
    sc.run(300);
    const auto task = sc.values(sc.server.app, "Server Ftp.Task Processing Time (sec)", 0);
    REQUIRE(task.size() == 1);
    CHECK_THAT(task[0], WithinAbs(0.05, 1e-9));  // the 50000-byte request, not the 512-byte reply
}

TEST_CASE("the Default transport row registers a custom application twice", "[apps][server]") {
    // acceptance test 21b
    AppDefinition custom;
    custom.name = "custom";
    custom.kind = AppKind::Custom;
    custom.custom.transport = "tcp+udp";
    Options o = options({custom}, {}, {});
    o.transport = "tcp+udp";
    AppScenario sc(o);
    sc.run(5);
    // The server builds one service record per protocol. (Neither tcp nor udp is attached to
    // our TPAL yet, so neither the pre-loaded registry nor the run-time SERV_REG handler
    // records them - the documented behaviour for an unattached transport, spec 5.1.)
    ClsvrMgr* srv = sc.clsvr(sc.server);
    REQUIRE(srv);
    const auto services = srv->server_services();
    REQUIRE(services.size() == 2);
    CHECK(services[0].name == "custom");
    CHECK(services[1].name == "custom");
    CHECK(services[0].port == kPortCustomTransport);
    CHECK(services[0].protocol == "tcp");
    CHECK(services[1].protocol == "udp");
    CHECK(sc.env().services().empty());
}

TEST_CASE("Server Performance.Load (tasks/sec) is a gauge of the open server sessions",
          "[apps][server]") {
    // acceptance test 21d
    // 0.6 s apart, not 0.5: at 0.5 the third session would open in the very instant the first
    // closes, and which of the two the gauge sees first is then the order of one instant
    // (finding K72: 1 2 1 2 1 0 under (source, seq), 1 2 3 2 1 0 in the reference's order,
    // where the open - two events from its arrival - precedes the close - three from the timer).
    // The subject here is the gauge, so the scenario has no such tie.
    Options o = options({ftp_app("ftp", "constant (0.6)", "constant (100000)", 1.0)}, {profile_for("ftp", 1.3)},
                        {"P"});
    o.services = {ServiceRow{"All Services", true, 100000, 0.0}};  // 1 s per file: sessions overlap
    AppScenario sc(o);
    sc.run(400);
    // Three transfers of 1 s each, started 0.6 s apart: the gauge rises to 2, and falls back as
    // each session closes (the server's TPAL closes it when the server sends CLOSE_CONFIRM, so
    // the close is recorded at the moment the job completes).
    const auto load = sc.values(sc.server.app, "Server Performance.Load (tasks/sec)");
    const std::vector<double> expected{1, 2, 1, 2, 1, 0};
    CHECK(load == expected);
    // `gna_clsvr_mgr_session_cleanup` writes the per-application gauge *before* decrementing
    // the session count, so on every close it reports one more than the global gauge
    // (spec 7.6, acceptance test 21d).
    const auto per_app = sc.values(sc.server.app, "Server Ftp.Load (sessions/sec)", 0);
    const std::vector<double> expected_per_app{1, 2, 2, 2, 2, 1};
    CHECK(per_app == expected_per_app);
}

TEST_CASE("TPAL picks a random host by Selection Weight", "[apps][server]") {
    // acceptance test 21c: weights 30 and 10 give a 0.75 / 0.25 split
    Options o = options({ftp_app("ftp", "constant (1)", "constant (100)", 1.0)}, {profile_for("ftp", 900)}, {"P"});
    o.destination_preferences = false;  // no Destination Preferences: TPAL selects a random host
    o.server_weights = {30, 10};
    o.sim_duration = 1100;
    AppScenario sc(o);
    sc.run(1050);
    CHECK(sc.net().errors().empty());
    double a = 0, b = 0;
    for (const auto& s : sc.stat(sc.servers[0].app, "Server Ftp.Traffic Received (packets/sec)", 0))
        if (s.value > 0) a += 1;
    for (const auto& s : sc.stat(sc.servers[1].app, "Server Ftp.Traffic Received (packets/sec)", 0))
        if (s.value > 0) b += 1;
    REQUIRE(a + b > 800);
    const double share = a / (a + b);
    INFO("server A got " << a << " of " << (a + b));
    CHECK_THAT(share, WithinAbs(0.75, 0.05));
}

TEST_CASE("two applications on the same port share one standing passive session", "[apps][server]") {
    // acceptance test 7: a server with two HTTP applications enabled registers both services but
    // opens exactly one passive session, because only one (protocol, port) pair is distinct.
    AppDefinition light = http_light("Web Browsing (Light HTTP1.1)");
    AppDefinition heavy = http_light("Web Browsing (Heavy HTTP1.1)");
    Options o = options({light, heavy}, {}, {});
    AppScenario sc(o);
    sc.run(5);
    CHECK(sc.net().errors().empty());
    ClsvrMgr* srv = sc.clsvr(sc.server);
    REQUIRE(srv);
    const auto services = srv->server_services();
    REQUIRE(services.size() == 2);
    CHECK(services[0].port == kPortHttp);
    CHECK(services[1].port == kPortHttp);
    CHECK(srv->server_sessions() == 1);
    // and TPAL knows both services under the same host, protocol and port
    const auto registered = sc.env().services();
    REQUIRE(registered.size() == 2);
    for (const auto& r : registered) {
        CHECK(r.host == "server");
        CHECK(r.protocol == "ddp");
        CHECK(r.port == kPortHttp);
    }
}

TEST_CASE("Remote login draws the inter-command time before the two sizes", "[apps][rlogin][p9]") {
    // Finding P9. `gna_rlogin_mgr.pr.c:480-482` samples, in this order, the inter-command time,
    // the terminal (command) size and the host (response) size. We sampled the two sizes first
    // and the gap last, so for a given seed each draw landed on the wrong quantity. Three
    // distinct distributions over one per-process stream make the swap visible: the gap's
    // outcome shows in the schedule, the sizes' in the packet lengths.
    //
    // Stated without pinning an outcome (rewritten 2026-12-31: the outcomes pinned here until
    // then were one stream's, and moved with the stream key, sim/docs/rng.md). A constant
    // distribution takes no draw, so replacing a distribution by a constant removes its draw from
    // the stream and leaves the others where they were. The gap is the FIRST draw if the first
    // gap is the same whether or not the sizes are drawn; the terminal size is the SECOND if the
    // first command's size is the same whether or not the host size is drawn.
    struct Seen {
        std::vector<double> times, sizes;
    };
    const auto run = [](const char* gap, const char* terminal, const char* host) {
        AppDefinition d;
        d.name = "telnet";
        d.kind = AppKind::RemoteLogin;
        d.symbolic_server = default_symbolic_server(AppKind::RemoteLogin);
        d.rlogin.inter_command = gap;
        d.rlogin.terminal_traffic = terminal;
        d.rlogin.host_traffic = host;
        AppScenario sc(options({d}, {profile_for("telnet", 25)}, {"P"}));
        sc.run(200);
        CHECK(sc.net().errors().empty());
        const auto t = sc.times(sc.client.app, "Client Remote Login.Traffic Sent (bytes/sec)", 0);
        const auto v = sc.values(sc.client.app, "Client Remote Login.Traffic Sent (bytes/sec)", 0);
        Seen out;
        for (std::size_t i = 0; i < v.size(); ++i)
            if (v[i] > 0) {
                out.times.push_back(t[i]);
                out.sizes.push_back(v[i]);
            }
        return out;
    };
    const Seen all = run("uniform (1, 3)", "uniform (100, 200)", "uniform (1000, 2000)");
    const Seen gap_only = run("uniform (1, 3)", "constant (150)", "constant (1500)");
    const Seen no_host = run("uniform (1, 3)", "uniform (100, 200)", "constant (1500)");
    REQUIRE(all.times.size() >= 3);
    REQUIRE(gap_only.times.size() >= 3);
    REQUIRE(no_host.times.size() >= 3);
    // The first command leaves at the application's start time either way; what the order
    // decides is which outcome became its size and which became the gap to the next command.
    CHECK_THAT(all.times[0], WithinAbs(100.0, 1e-9));
    const double gap = all.times[1] - all.times[0];
    CHECK(gap > 1.0);
    CHECK(gap < 3.0);
    CHECK(all.times[1] == gap_only.times[1]);  // the gap is the first draw
    CHECK(gap_only.sizes[0] == 150.0);
    CHECK(all.sizes[0] == no_host.sizes[0]);   // the terminal size is the second
    CHECK(all.times[1] == no_host.times[1]);
    CHECK(all.sizes[0] >= 100.0);
    CHECK(all.sizes[0] <= 200.0);
    // And the comparison can tell: had the size been drawn first, it would be the first draw
    // scaled to its own range, which the gap's draw gives away.
    CHECK(all.sizes[0] != std::floor(100.0 + 100.0 * (gap - 1.0) / 2.0));
}

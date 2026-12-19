// The custom application: tasks, phases, the request/response traffic of a phase and the
// response-time statistics (spec 11, 12.3).
#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include "appnet.hpp"

using namespace netlab;
using namespace netlab::apps;
using namespace netlab::apps::testing;
using Catch::Matchers::WithinAbs;

namespace {

PhaseDef phase(std::string name, std::string destination, int requests, double request_bytes, int packets_per_request,
               int packets_per_response, double response_bytes, double processing = 0,
               ReqRespPattern pattern = ReqRespPattern::Serial) {
    PhaseDef p;
    p.name = std::move(name);
    p.source = "Originating Source";
    p.destination = std::move(destination);
    p.start_after = "Previous Phase";
    p.pattern = pattern;
    p.src_dest.initialization_time = "constant (0)";
    p.src_dest.request_count = "constant (" + std::to_string(requests) + ")";
    p.src_dest.interrequest_time = "constant (1)";
    p.src_dest.packet_size = "constant (" + std::to_string(request_bytes) + ")";
    p.src_dest.packets_per = "constant (" + std::to_string(packets_per_request) + ")";
    p.src_dest.interpacket_time = "constant (0.01)";
    p.dest_src.packet_size = "constant (" + std::to_string(response_bytes) + ")";
    p.dest_src.packets_per = "constant (" + std::to_string(packets_per_response) + ")";
    p.dest_src.interpacket_time = "constant (0.02)";
    p.dest_src.processing_time = "constant (" + std::to_string(processing) + ")";
    return p;
}

AppDefinition custom_app(std::string name, std::vector<std::string> tasks,
                         TaskOrdering ordering = TaskOrdering::SerialOrdered) {
    AppDefinition d;
    d.name = std::move(name);
    d.kind = AppKind::Custom;
    d.symbolic_server = "Custom Server";
    d.custom.ordering = ordering;
    d.custom.transport = "ddp";
    for (auto& t : tasks) d.custom.tasks.push_back(CustomTaskRow{std::move(t), 10});
    return d;
}

struct CustomScenario {
    Options o;
    std::vector<TaskDef> tasks;
};

// A scenario with the Task Config object, the custom application and one profile.
class Run {
public:
    Run(std::vector<TaskDef> tasks, AppDefinition app, double duration = -1, std::uint64_t seed = 1) {
        o_.apps = {app};
        ProfileDef p = one_app_profile("P", app.name, "constant (100)", "constant (0)");
        p.apps[0].duration = duration > 0 ? "constant (" + std::to_string(duration) + ")" : "End of Last Task";
        o_.profiles = {p};
        o_.client_profiles = {"P"};
        o_.services = {ServiceRow{"All Services", true, 1000000, 0.0}};
        o_.seed = seed;
        sc_ = std::make_unique<AppScenario>(o_);
        const ObjId taskcfg = add_task_config(sc_->net());
        write_tasks(sc_->net(), taskcfg, tasks);
    }
    AppScenario& sc() { return *sc_; }

private:
    Options o_;
    std::unique_ptr<AppScenario> sc_;
};

}  // namespace

TEST_CASE("one task with one phase: request packets, response packets and the round trip",
          "[custom]") {
    TaskDef t;
    t.name = "task1";
    t.phases = {phase("p1", "Custom Server", 2, 1024, 3, 2, 512, 0.05)};
    Run run({t}, custom_app("custom", {"task1"}));
    run.sc().run(300);
    CHECK(run.sc().net().errors().empty());

    // the phase statistics live in a group named after the phase
    const auto req_size = run.sc().values(run.sc().client.app, "p1.Request Size (bytes)", 0);
    REQUIRE(req_size.size() == 2);
    for (double v : req_size) CHECK(v == 3 * 1024);
    const auto rtt = run.sc().stat(run.sc().client.app, "p1.Request Response Round Trip Time (seconds)", 0);
    REQUIRE(rtt.size() == 2);
    // 3 request packets spaced 0.01 s + 1 ms link + 0.05 s processing + 2 response packets
    // spaced 0.02 s + 1 ms link
    CHECK_THAT(rtt[0].value, WithinAbs(0.02 + 0.001 + 0.05 + 0.02 + 0.001, 1e-9));
    const auto proc = run.sc().values(run.sc().server.app, "p1.Request Processing Time (seconds)", 0);
    REQUIRE(proc.size() == 2);
    for (double v : proc) CHECK_THAT(v, WithinAbs(0.05, 1e-12));
    // the second request follows the full response by the interrequest time (serial pattern)
    CHECK_THAT(rtt[1].time.seconds() - rtt[0].time.seconds(), WithinAbs(1.0 + 0.02 + 0.001 + 0.05 + 0.02 + 0.001,
                                                                        1e-9));
    // the task and application response times are written once
    CHECK(run.sc().values(run.sc().client.app, "task1.Task Response Time (seconds)", 0).size() == 1);
    CHECK(run.sc()
              .values(run.sc().client.app, "Custom Application.Application Response Time (seconds)", 0)
              .size() == 1);
    CHECK(run.sc().global("Custom Application.Application Response Time (seconds)").size() == 1);
}

TEST_CASE("the REQ->REQ->...RESP pattern does not wait for the response", "[custom]") {
    TaskDef t;
    t.name = "task1";
    t.phases = {phase("p1", "Custom Server", 3, 100, 1, 1, 100, 0.5, ReqRespPattern::Concurrent)};
    Run run({t}, custom_app("custom", {"task1"}));
    run.sc().run(300);
    CHECK(run.sc().net().errors().empty());
    const auto req = run.sc().stat(run.sc().client.app, "p1.Request Size (bytes)", 0);
    REQUIRE(req.size() == 3);
    // the requests are one interrequest time apart although the responses take 0.5 s
    CHECK_THAT(req[1].time.seconds() - req[0].time.seconds(), WithinAbs(1.0, 1e-9));
    CHECK_THAT(req[2].time.seconds() - req[1].time.seconds(), WithinAbs(1.0, 1e-9));
}

// Finding P4. The reference declares `Interpacket Time` twice, once per traffic direction, and the
// two declarations carry DIFFERENT defaults: `constant (0)` under `Source->Dest Traffic`
// (`task_config.pr.m:@36477`) and `exponential (1.0)` under `Dest->Source Traffic` (`:@45989`). We
// had one `PhaseTraffic` type with `constant (0)` on both, so a multi-packet response left the
// destination all at once instead of being paced a mean of one second apart.
TEST_CASE("a response of many packets is paced by the Dest->Source interpacket default", "[custom]") {
    TaskDef t;
    t.name = "task1";
    PhaseDef p;
    p.name = "p1";
    p.source = "Originating Source";
    p.destination = "Custom Server";
    p.src_dest.initialization_time = "constant (0)";
    // 60 two-packet responses, each paced by its own draw of the default distribution
    p.src_dest.request_count = "constant (60)";
    p.src_dest.interrequest_time = "constant (0.5)";
    p.src_dest.packet_size = "constant (100)";
    p.src_dest.packets_per = "constant (1)";
    p.src_dest.interpacket_time = "constant (0)";
    p.dest_src.packet_size = "constant (100)";
    p.dest_src.packets_per = "constant (2)";
    p.dest_src.processing_time = "constant (0)";
    // `Dest->Source Interpacket Time` is deliberately NOT set: the default is what is under test.
    // A CHECK and not a REQUIRE, so that reverting the default still exercises the paced-response
    // assertions below rather than stopping at the string.
    CHECK(p.dest_src.interpacket_time == "exponential (1.0)");
    t.phases = {p};
    Run run({t}, custom_app("custom", {"task1"}));
    run.sc().run(400);
    CHECK(run.sc().net().errors().empty());
    const auto rtt = run.sc().values(run.sc().client.app, "p1.Request Response Round Trip Time (seconds)", 0);
    REQUIRE(rtt.size() == 60);
    // Each round trip is 1 ms out + one interpacket gap + 1 ms back. With `constant (0)` both
    // response packets left at the same instant and every round trip was exactly 0.002 s.
    double sum = 0;
    for (double v : rtt) {
        CHECK(v > 0.002);
        sum += v - 0.002;
    }
    // 60 draws of exponential (1.0): the sample mean is 1.0, standard error 1/sqrt(60) = 0.13
    CHECK_THAT(sum / 60.0, WithinAbs(1.0, 0.4));
}

TEST_CASE("a phase with no destination is processing only", "[custom]") {
    TaskDef t;
    t.name = "task1";
    PhaseDef p = phase("p1", "Not Applicable", 1, 100, 1, 1, 100);
    p.src_dest.initialization_time = "constant (2)";
    t.phases = {p, phase("p2", "Custom Server", 1, 200, 1, 1, 400)};
    Run run({t}, custom_app("custom", {"task1"}));
    run.sc().run(300);
    CHECK(run.sc().net().errors().empty());
    // nothing was sent for p1, and p2 started after p1's initialisation time
    CHECK(run.sc().values(run.sc().client.app, "p1.Request Size (bytes)", 0).empty());
    const auto req = run.sc().stat(run.sc().client.app, "p2.Request Size (bytes)", 0);
    REQUIRE(req.size() == 1);
    CHECK(req[0].value == 200);
    CHECK_THAT(req[0].time.seconds(), WithinAbs(102.0, 1e-9));
}

TEST_CASE("No Response: the phase ends when the last request leaves", "[custom]") {
    TaskDef t;
    t.name = "task1";
    PhaseDef p = phase("p1", "Custom Server", 2, 100, 1, 0, 0);
    p.end_when = PhaseEnd::FinalRequestLeavesSource;
    t.phases = {p};
    Run run({t}, custom_app("custom", {"task1"}));
    run.sc().run(300);
    CHECK(run.sc().net().errors().empty());
    CHECK(run.sc().values(run.sc().client.app, "p1.Request Size (bytes)", 0).size() == 2);
    CHECK(run.sc().values(run.sc().client.app, "p1.Request Response Round Trip Time (seconds)", 0).empty());
    CHECK(run.sc().values(run.sc().client.app, "task1.Task Response Time (seconds)", 0).size() == 1);
}

TEST_CASE("two tasks run one after the other", "[custom]") {
    TaskDef a;
    a.name = "taskA";
    a.phases = {phase("pa", "Custom Server", 1, 100, 1, 1, 100)};
    TaskDef b;
    b.name = "taskB";
    b.phases = {phase("pb", "Custom Server", 1, 100, 1, 1, 100)};
    Run run({a, b}, custom_app("custom", {"taskA", "taskB"}));
    run.sc().run(300);
    CHECK(run.sc().net().errors().empty());
    const auto ra = run.sc().stat(run.sc().client.app, "taskA.Task Response Time (seconds)", 0);
    const auto rb = run.sc().stat(run.sc().client.app, "taskB.Task Response Time (seconds)", 0);
    REQUIRE(ra.size() == 1);
    REQUIRE(rb.size() == 1);
    CHECK(rb[0].time > ra[0].time);
    const auto app_rt = run.sc().values(run.sc().client.app, "Custom Application.Application Response Time (seconds)", 0);
    REQUIRE(app_rt.size() == 1);
    CHECK(app_rt[0] >= ra[0].value + rb[0].value);
    // the active instance count goes up and back down
    const auto count = run.sc().values(run.sc().client.app, "Custom Application.Active Custom Application Instance Count");
    REQUIRE(count.size() == 2);
    CHECK(count[0] == 1);
    CHECK(count[1] == 0);
}

TEST_CASE("Number Of Used Tasks limits how many tasks of a random order run", "[custom]") {
    TaskDef a;
    a.name = "taskA";
    a.phases = {phase("pa", "Custom Server", 1, 100, 1, 1, 100)};
    TaskDef b;
    b.name = "taskB";
    b.phases = {phase("pb", "Custom Server", 1, 100, 1, 1, 100)};
    TaskDef c;
    c.name = "taskC";
    c.phases = {phase("pc", "Custom Server", 1, 100, 1, 1, 100)};
    AppDefinition app = custom_app("custom", {"taskA", "taskB", "taskC"}, TaskOrdering::SerialRandom);
    app.custom.used_tasks = 2;
    Run run({a, b, c}, app);
    run.sc().run(300);
    CHECK(run.sc().net().errors().empty());
    int ran = 0;
    for (const char* name : {"taskA.Task Response Time (seconds)", "taskB.Task Response Time (seconds)",
                             "taskC.Task Response Time (seconds)"})
        ran += static_cast<int>(run.sc().values(run.sc().client.app, name, 0).size());
    CHECK(ran == 2);
    CHECK(run.sc().values(run.sc().client.app, "Custom Application.Application Response Time (seconds)", 0).size() == 1);
}

// Rewritten with finding P2. This case used to assert the three request/response phases named
// `client hello` / `server hello` / `key exchange` that this repository had invented; the
// reference's `Example Tasks` symbol carries eight one-way phases for `ssl_handshake` and eleven
// for `ssl_client_authenticate`, with `Dest->Source Traffic = No Response`, chained by
// `Previous Phase Ends`.
TEST_CASE("the example tasks of the Task Config object round-trip and run", "[custom]") {
    const auto tasks = example_tasks();
    REQUIRE(tasks.size() == 2);
    REQUIRE(tasks[0].phases.size() == 8);
    REQUIRE(tasks[1].phases.size() == 11);
    // only the first phase of each task starts with the application; the rest chain
    for (const TaskDef& t : tasks) {
        CHECK(t.phases[0].start_after == "Application Starts");
        for (std::size_t i = 1; i < t.phases.size(); ++i) CHECK(t.phases[i].start_after == "Previous Phase Ends");
    }
    AppDefinition app = custom_app("custom", {"ssl_handshake"});
    Run run(tasks, app);
    run.sc().run(300);
    CHECK(run.sc().net().errors().empty());
    // Eight one-way 4-byte requests. `change_cipher_spec` and `finished` each name two phases of
    // the handshake, so their statistic group carries two values.
    const std::vector<std::pair<const char*, std::size_t>> expected = {{"server_hello", 1},
                                                                      {"certificate", 1},
                                                                      {"server_hello_done", 1},
                                                                      {"change_cipher_spec", 2},
                                                                      {"client_key_exchange", 1},
                                                                      {"finished", 2}};
    std::size_t requests = 0;
    for (const auto& [phase_name, count] : expected) {
        const auto v = run.sc().values(run.sc().client.app, std::string(phase_name) + ".Request Size (bytes)", 0);
        INFO("phase " << phase_name);
        REQUIRE(v.size() == count);
        for (double b : v) CHECK(b == 4);
        requests += v.size();
    }
    CHECK(requests == 8);
    // `No Response`: nothing comes back, so no round trip is ever measured
    for (const auto& [phase_name, count] : expected) {
        (void)count;
        INFO("phase " << phase_name);
        CHECK(run.sc()
                  .values(run.sc().client.app,
                          std::string(phase_name) + ".Request Response Round Trip Time (seconds)", 0)
                  .empty());
    }
    CHECK(run.sc().values(run.sc().client.app, "ssl_handshake.Task Response Time (seconds)", 0).size() == 1);
}

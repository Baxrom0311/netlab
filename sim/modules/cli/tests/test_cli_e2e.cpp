// The real `netlab` executable: exit codes, stream separation and --help for every subcommand.
// Running the binary (and not only dispatch()) is what proves main(), the exit-code mapping and
// the stdout/stderr split.
#include <catch2/catch_test_macros.hpp>

#include <sys/wait.h>

#include <array>
#include <cstdio>
#include <cstdlib>
#include <fstream>
// GCC 15 raises -Wmaybe-uninitialized false positives from inside its own <regex> headers as
// soon as this translation unit is optimised: std::function's move constructor is inlined into
// std::__detail::_NFA<...>::_M_insert_subexpr_begin/_end, and the diagnostic points at
// std_function.h, not at any code here. The project sets no default CMAKE_BUILD_TYPE and is
// clean that way, but with -Werror the warnings make any optimised configuration (for instance
// -DCMAKE_BUILD_TYPE=RelWithDebInfo, which is -O2 -g -DNDEBUG on top of the project's
// ASan/UBSan flags) fail to build. Suppressed here rather than globally: it is this header's
// bug, and the suppression must not cover our own code.
#if defined(__GNUC__) && !defined(__clang__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wmaybe-uninitialized"
#endif
#include <regex>
#if defined(__GNUC__) && !defined(__clang__)
#pragma GCC diagnostic pop
#endif
#include <sstream>
#include <string>
#include <vector>

#include "helpers.hpp"
#include "netlab/cli/commands.hpp"

using namespace netlab;
using namespace netlab::cli::test;

namespace {

struct Exec {
    int code = -1;
    std::string out;
    std::string err;
};

std::string shell_quote(const std::string& s) {
    std::string out = "'";
    for (char c : s) {
        if (c == '\'') out += "'\\''";
        else out += c;
    }
    out += "'";
    return out;
}

// Runs the netlab binary with `args`, capturing stdout and stderr separately.
// `env`, when given, is one NAME=value put before the command.
Exec exec_netlab(const std::vector<std::string>& args, const TempDir& tmp, const std::string& env = {}) {
    const auto out_file = (tmp / "stdout.txt").string();
    const auto err_file = (tmp / "stderr.txt").string();
    std::string cmd = env.empty() ? std::string() : env + " ";
    cmd += shell_quote(NETLAB_CLI_EXE);
    for (const auto& a : args) cmd += " " + shell_quote(a);
    cmd += " >" + shell_quote(out_file) + " 2>" + shell_quote(err_file);
    Exec e;
    const int rc = std::system(cmd.c_str());
    e.code = (rc >= 0 && WIFEXITED(rc)) ? WEXITSTATUS(rc) : -1;
    e.out = read_text(out_file);
    e.err = read_text(err_file);
    return e;
}

}  // namespace

TEST_CASE("the binary runs a model and reports on stdout only") {
    TempDir tmp("e2e_run");
    const auto model_path = write_model(chain_model(0.01, 1024, 7, 0.3), tmp / "chain.nlm");
    const auto r = exec_netlab({"run", model_path, "--out", (tmp / "r").string()}, tmp);
    CAPTURE(r.out, r.err);
    CHECK(r.code == 0);
    CHECK(r.err.empty());
    CHECK(r.out.find("seed: 7") != std::string::npos);
    CHECK(std::filesystem::exists(tmp / "r" / "scalars.bin"));
}

TEST_CASE("progress goes to stderr, results to stdout") {
    TempDir tmp("e2e_streams");
    const auto model_path = write_model(chain_model(0.01, 1024, 7, 0.3), tmp / "chain.nlm");
    const auto r = exec_netlab({"run", model_path, "--out", (tmp / "r").string(), "--progress"}, tmp);
    CHECK(r.code == 0);
    CHECK(r.err.find("netlab: t=") != std::string::npos);
    CHECK(r.out.find("netlab: t=") == std::string::npos);
    CHECK(r.out.find("seed: 7") != std::string::npos);
}

TEST_CASE("exit codes of the binary match the documented table") {
    TempDir tmp("e2e_codes");
    const auto model_path = write_model(chain_model(0.1, 1024, 7, 0.1), tmp / "chain.nlm");
    CHECK(exec_netlab({"info"}, tmp).code == 0);
    CHECK(exec_netlab({}, tmp).code == 2);                       // no command
    CHECK(exec_netlab({"nosuchcommand"}, tmp).code == 2);
    CHECK(exec_netlab({"run"}, tmp).code == 2);                  // no model
    CHECK(exec_netlab({"run", "--nope", model_path}, tmp).code == 2);
    CHECK(exec_netlab({"run", (tmp / "missing.nlm").string()}, tmp).code == 3);
    CHECK(exec_netlab({"stats", (tmp / "missing").string()}, tmp).code == 5);
    // A run whose output directory cannot be created: 5 (results error).
    const auto blocked = (tmp / "chain.nlm").string();  // an existing *file* as --out
    CHECK(exec_netlab({"run", model_path, "--out", blocked}, tmp).code == 5);
}

TEST_CASE("every subcommand has --help and prints its usage line to stdout") {
    TempDir tmp("e2e_help");
    for (const auto& sub : cli::subcommands()) {
        const auto r = exec_netlab({std::string(sub.name), "--help"}, tmp);
        CAPTURE(sub.name, r.out, r.err);
        CHECK(r.code == 0);
        CHECK(r.err.empty());
        CHECK(r.out.find(std::string("usage: netlab ") + std::string(sub.name)) != std::string::npos);
        CHECK(r.out.find("exit codes:") != std::string::npos);
        // -h is the short form of --help everywhere.
        CHECK(exec_netlab({std::string(sub.name), "-h"}, tmp).out == r.out);
    }
}

TEST_CASE("the top-level help lists every subcommand and the exit codes") {
    TempDir tmp("e2e_tophelp");
    const auto r = exec_netlab({"--help"}, tmp);
    CHECK(r.code == 0);
    for (const auto& sub : cli::subcommands()) CHECK(r.out.find(std::string(sub.name)) != std::string::npos);
    CHECK(r.out.find("exit codes:") != std::string::npos);
    CHECK(exec_netlab({"help"}, tmp).out == r.out);
    // Without arguments the usage goes to stderr and the exit code is a usage error.
    const auto none = exec_netlab({}, tmp);
    CHECK(none.out.empty());
    CHECK(none.err.find("usage: netlab") != std::string::npos);
}

TEST_CASE("version") {
    TempDir tmp("e2e_version");
    const auto r = exec_netlab({"version"}, tmp);
    CHECK(r.code == 0);
    CHECK(r.out == std::string("netlab ") + std::string(cli::kVersion) + "\n");
    CHECK(exec_netlab({"--version"}, tmp).out == r.out);
}

TEST_CASE("a full workflow through the binary: pack, verify, batch, stats") {
    TempDir tmp("e2e_flow");
    const auto json_path = (tmp / "chain.json").string();
    write_model(chain_model(0.01, 1024, 7, 0.4, 1e-4), json_path);
    const auto nlm = (tmp / "chain.nlm").string();
    REQUIRE(exec_netlab({"pack", json_path, "--out", nlm}, tmp).code == 0);
    REQUIRE(exec_netlab({"verify", nlm}, tmp).code == 0);
    const auto sweep = (tmp / "sweep").string();
    REQUIRE(exec_netlab({"batch", nlm, "--out", sweep, "--seed-count", "4", "--jobs", "2"}, tmp).code == 0);
    const auto stats = exec_netlab({"stats", "--aggregate", "--filter", "n1.proc:*", "--format", "json",
                                    (tmp / "sweep" / "seed-1").string(), (tmp / "sweep" / "seed-2").string(),
                                    (tmp / "sweep" / "seed-3").string(), (tmp / "sweep" / "seed-4").string()},
                                   tmp);
    CAPTURE(stats.out, stats.err);
    CHECK(stats.code == 0);
    CHECK(stats.out.find("\"runs\": 4") != std::string::npos);
    CHECK(stats.out.find("End-to-End Delay") != std::string::npos);
}

// Four children share one stderr. Each progress line is composed in full and written with a
// single insertion, so it reaches the terminal as one write(2) and cannot be cut in half by a
// sibling - which is what the seed tag is for in the first place.
TEST_CASE("progress lines of a parallel sweep are whole lines") {
    TempDir tmp("e2e_progress_par");
    const auto model_path = write_model(chain_model(0.005, 1024, 7, 0.2), tmp / "chain.nlm");
    const auto r = exec_netlab({"batch", model_path, "--out", (tmp / "s").string(), "--seed-count", "4",
                                "--jobs", "4", "--progress"},
                               tmp);
    CAPTURE(r.err.substr(0, 2000));
    REQUIRE(r.code == 0);
    const std::regex grammar(R"(^netlab: seed=[0-9]+ t=[0-9][0-9.eE+-]*s [0-9]+\.[0-9]% events=[0-9]+$)");
    std::size_t lines = 0, bad = 0;
    std::string first_bad;
    std::istringstream in(r.err);
    for (std::string line; std::getline(in, line);) {
        if (line.empty()) continue;
        ++lines;
        if (!std::regex_match(line, grammar)) {
            ++bad;
            if (first_bad.empty()) first_bad = line;
        }
    }
    CAPTURE(first_bad);
    CHECK(lines > 300);  // ~100 lines per seed
    CHECK(bad == 0);
}

namespace {

model::Value e2e_str(std::string v) {
    model::Value x;
    x.kind = model::ValueKind::String;
    x.s = std::move(v);
    return x;
}
model::Value e2e_int(std::int64_t v) {
    model::Value x;
    x.kind = model::ValueKind::Int;
    x.i = v;
    return x;
}

// dA, s, d, dB on the process graph: a simple_source-to-sink pair a microsecond apart and two
// nodes running the reference's dist_source, which keeps network-wide state in a file-scope
// variable and so must run in one partition (finding K50; sim/docs/process.md 8.3c).
model::Model confined_model() {
    model::Model m;
    m.name = "confined";
    m.format_minor = model::kFormatMinor;
    model::NodeModel src;
    src.name = "src_node";
    src.modules.push_back(model::Module{"gen", model::ModuleKind::Processor, "simple_source",
                                        {model::NamedValue{"Packet Interarrival Time", e2e_str("constant (0.01)")},
                                         model::NamedValue{"Packet Size", e2e_str("constant (1024)")}}});
    model::NodeModel snk;
    snk.name = "sink_node";
    snk.modules.push_back(model::Module{"snk", model::ModuleKind::Processor, "sink", {}});
    model::Value row;
    row.kind = model::ValueKind::Compound;
    row.fields = {model::NamedValue{"Distribution Parameters", e2e_str("exponential (1)")},
                  model::NamedValue{"Restriction on Outcome Values", e2e_int(2)}};
    model::Value rows;
    rows.kind = model::ValueKind::List;
    rows.items = {row};
    model::NodeModel dist;
    dist.name = "dist_node";
    dist.modules.push_back(model::Module{"dist_source", model::ModuleKind::Processor, "dist_source",
                                         {model::NamedValue{"Number of Samples/Distribution", e2e_int(100)},
                                          model::NamedValue{"Distribution Specification", rows}}});
    m.node_models = {src, snk, dist};
    // A document names the process models its modules run; their bodies are the registry's.
    for (const char* pm : {"simple_source", "sink", "dist_source"}) {
        model::ProcessModel p;
        p.name = pm;
        m.process_models.push_back(p);
    }
    m.nodes = {model::Node{"dA", "", "dist_node", 0, 0, {}}, model::Node{"s", "", "src_node", 0, 0, {}},
               model::Node{"d", "", "sink_node", 0, 0, {}}, model::Node{"dB", "", "dist_node", 0, 0, {}}};
    m.streams.push_back(model::Stream{"s-d", "s", "gen", 0, "d", "snk", 0, SimTime::from_seconds(1e-6), false});
    model::Scenario sc;
    sc.name = "one";
    sc.seed = 3;
    sc.duration = SimTime::from_seconds(1.0);
    m.scenarios = {sc};
    return m;
}

// The same graph with dB's dist_source replaced by the reference's simple_jammer_source on jB:
// two DIFFERENT models that share one C object, oms_dist_support.ex.c's distribution-handle cache
// (refport/src/ref_shared_state.inc; sim/docs/process.md 8.3b). The jammer starts at 10 s, after
// the run.
model::Model shared_object_model() {
    model::Model m = confined_model();
    m.name = "shared-object";
    model::NodeModel jam;
    jam.name = "jam_node";
    jam.modules.push_back(model::Module{"jam", model::ModuleKind::Processor, "simple_jammer_source", {}});
    m.node_models.push_back(jam);
    model::ProcessModel p;
    p.name = "simple_jammer_source";
    m.process_models.push_back(p);
    m.nodes.back() = model::Node{"jB", "", "jam_node", 0, 0, {}};
    return m;
}

}  // namespace

TEST_CASE("a confined model runs partitioned and a run given fewer partitions than asked says why") {
    // Until 2026-12-31 both runs below aborted at dist_source's first invocation: round-robin put
    // dA and dB in two partitions. The partitioner now keeps them in one; when that costs a
    // partition, one line on stderr says so before the run, naming the model and the nodes.
    TempDir tmp("e2e_confined");
    const auto model_path = (tmp / "confined.nlm").string();
    {
        const auto w = model::write_file(confined_model(), model_path);
        INFO((w ? std::string() : w.error().to_string()));
        REQUIRE(w.has_value());
    }
    // dist_source allocates its row table in dist_source_sv_init and its termination block is
    // empty (refport/ref/src/dist_source.pr.c:137), so a sanitized netlab would end with
    // LeakSanitizer's exit code. Suppressed for that procedure only, as validate/src/main.cpp does.
    const auto supp = tmp / "lsan.supp";
    { std::ofstream(supp) << "leak:dist_source_sv_init\n"; }
    const std::string env = "LSAN_OPTIONS=" + shell_quote("suppressions=" + supp.string() + ":print_suppressions=0");
    const auto two = exec_netlab({"run", model_path, "--partitions", "2", "--out", (tmp / "r2").string()}, tmp, env);
    CAPTURE(two.out, two.err);
    CHECK(two.code == 0);
    CHECK(two.err.find("netlab: note:") == std::string::npos);  // dA, dB in 0 and s in 1: two, as asked
    const auto four = exec_netlab({"run", model_path, "--partitions", "4", "--out", (tmp / "r4").string()}, tmp, env);
    CAPTURE(four.out, four.err);
    CHECK(four.code == 0);
    CHECK(four.err.find("netlab: note: --partitions 4 gives 3 partitions (4 without confinement): dist_source keeps "
                        "network-wide state in file-scope variables, so dA and dB share one partition\n") !=
          std::string::npos);
    // Said once.
    CHECK(four.err.find("netlab: note:") == four.err.rfind("netlab: note:"));
}

TEST_CASE("two models that share an object run partitioned in one partition, and the note names the object") {
    // Until 2027-01-01 the partitioner dealt dA and jB apart at --partitions 4, and refport refused
    // the run before it began (src/ref_shared_state.cpp). refport now registers the shared object
    // as a constraint, so the two share a partition and the note names the object. The count is
    // ref_shared_state.inc's: 30 since sim/atm-spvc added ams_atm_call_control, ams_basetraf and
    // oms_basetraf_src to the object's models (27 before).
    TempDir tmp("e2e_shared_object");
    const auto model_path = (tmp / "shared.nlm").string();
    {
        const auto w = model::write_file(shared_object_model(), model_path);
        INFO((w ? std::string() : w.error().to_string()));
        REQUIRE(w.has_value());
    }
    const auto supp = tmp / "lsan.supp";
    { std::ofstream(supp) << "leak:dist_source_sv_init\nleak:simple_jammer_source\n"; }
    const std::string env = "LSAN_OPTIONS=" + shell_quote("suppressions=" + supp.string() + ":print_suppressions=0");
    const auto four = exec_netlab({"run", model_path, "--partitions", "4", "--out", (tmp / "r4").string()}, tmp, env);
    CAPTURE(four.out, four.err);
    CHECK(four.code == 0);
    CHECK(four.err.find("netlab: note: --partitions 4 gives 3 partitions (4 without confinement): "
                        "oms_dist_support.ex.c:known_dist_handle_mapping is one C object shared by 30 models, so dA "
                        "and jB share one partition\n") != std::string::npos);
    CHECK(four.err.find("netlab: note:") == four.err.rfind("netlab: note:"));
}

// The minimal harness of sim/tools/opnet/bulk_import.py: one reference process model, registered
// beside the whole product's registry, instantiated alone in one processor module, run for 10 ms
// of simulated time, and reported as plain `key value` lines on stdout.
//
// PROVENANCE: ours. Nothing here is taken from the reference. It is a TOOL, not part of the
// product: bulk_import.py compiles it with a test translation unit's own flags out of the build's
// compile_commands.json, links it once per model with a generated registration file (which names
// the model's entry points and carries its state table) and the model's scratch archive, and runs
// it under the build's sanitizers. Its report is what the tool classifies; it decides nothing
// itself.
//
//   harness run    the model in one module of one node, one partition, one thread
//   harness det    the model in two nodes on two partitions (one, if the model reaches
//                  network-wide state) at 1 and then at 2 threads; prints both digests and
//                  whether they are identical
//
// Every line it prints starts with "BULK ", so the classifier can tell its report from what the
// model and the product write to stdout.
#include <cstdint>
#include <cstdio>
#include <format>
#include <memory>
#include <string>
#include <vector>

#include "netlab/apps/config.hpp"
#include "netlab/process/module.hpp"
#include "netlab/refport/ref_process.hpp"
#include "netlab/registry/all_models.hpp"

namespace netlab::bulk {

// Defined by the generated registration file the tool writes for each model.
struct Entry {
    const refport::RefModel* model;
    // The tool's reading of the state audit: does the model's closure reach a mutable object with
    // static storage? If it does, the two instances of `det` go in one partition.
    bool reaches_static_state;
    process::KpStatus (*declare)(process::Network&, process::ObjId);
};
// The model under test first, then each model it creates by name that the product lacks.
const std::vector<Entry>& entries();

}  // namespace netlab::bulk

namespace {

using namespace netlab;

std::string one_line(std::string s) {
    for (char& c : s)
        if (c == '\n' || c == '\r' || c == '\t') c = ' ';
    return s;
}

void say(const std::string& key, const std::string& value) {
    std::printf("BULK %s %s\n", key.c_str(), one_line(value).c_str());
    std::fflush(stdout);
}

bool register_bulk(process::Network& net) {
    bool ok = true;
    for (const bulk::Entry& e : bulk::entries()) {
        const refport::RefModel* m = e.model;
        auto r = net.models().add(m->name, [m] {
            return std::unique_ptr<process::Process>(std::make_unique<refport::RefProcess>(*m));
        });
        if (!r) {
            say("register-refused", std::format("{}: {}", m->name, std::string(process::to_string(r.error()))));
            ok = false;
        }
        if (e.declare) {
            auto d = net.models().add_declarer(m->name, e.declare);
            if (!d) say("declarer-refused", std::format("{}: {}", m->name, std::string(process::to_string(d.error()))));
        }
    }
    return ok;
}

// Everything a run produced, as text -- the shape of ethernet/tests/test_determinism.cpp's digest,
// with each module's root process state added.
std::string digest(process::Network& net) {
    std::string out;
    for (const auto& m : net.modules()) {
        out += std::format("module {}\n", m->hname());
        if (process::Process* p = m->process(m->root()))
            out += std::format("  state {} invocations {}\n", p->engine().state_name(), p->engine().invocations());
        for (const auto& st : m->stats()) {
            out += std::format("  stat {} [{}]\n", st.name, st.dim_index);
            for (const auto& sm : st.samples) out += std::format("    {} {}\n", sm.time.ps(), sm.value);
        }
        for (const auto& sc : m->scalars()) out += std::format("  scalar {} {}\n", sc.name, sc.value);
    }
    for (const std::string& name : net.global_stat_names()) {
        out += std::format("global {}\n", name);
        for (const auto& sm : net.global_stat(name)) out += std::format("  {} {}\n", sm.time.ps(), sm.value);
    }
    for (const std::string& line : net.logs()) out += std::format("log {}\n", line);
    for (const auto& e : net.errors()) out += std::format("error {} {}\n", e.time.ps(), e.message);
    if (net.sim_ended()) out += std::format("ended {} {}\n", net.end_time().ps(), net.end_message());
    return out;
}

std::uint64_t fnv1a(const std::string& s) {
    std::uint64_t h = 1469598103934665603ull;
    for (unsigned char c : s) {
        h ^= c;
        h *= 1099511628211ull;
    }
    return h;
}

constexpr auto kRunFor = SimTime::from_ms(10);

int run_mode() {
    const bulk::Entry& top = bulk::entries().front();
    process::Network net({.seed = 1});
    say("model", top.model->name);
    if (!register_bulk(net)) return 3;
    auto env = std::make_shared<apps::AppsEnv>();
    const auto reg = registry::register_all_process_models(net, env);
    say("product-models", std::to_string(reg.registered));
    const process::ObjId node = *net.add_node("node0", 0);
    process::ModuleAttrs a;
    a.process_model = top.model->name;
    auto mod = net.add_module(node, "proc", process::ModuleKind::Processor, a);
    if (!mod) {
        say("add-module-failed", std::string(process::to_string(mod.error())));
        return 3;
    }
    say("phase", "run");
    const auto r = net.run_until(kRunFor, false);
    say("run-ok", r ? "1" : "0");
    if (!r) say("run-error", std::string(process::to_string(r.error())));
    for (const auto& e : net.errors())
        say("error", std::format("{} {}", e.time.ps(), e.message));
    say("sim-ended", net.sim_ended() ? "1" : "0");
    if (net.sim_ended()) say("end-message", std::format("{} {}", net.end_time().ps(), net.end_message()));
    process::ProcessorModule* m = net.module(*mod);
    if (m == nullptr) {
        say("no-module", "");
        return 0;
    }
    auto* p = dynamic_cast<refport::RefProcess*>(m->process(m->root()));
    say("root-process", p ? "1" : "0");
    if (p != nullptr) {
        const std::string state(p->engine().state_name());
        say("state", state);
        bool forced = false;
        for (const auto& s : p->fsm().states)
            if (s.name == state) forced = s.forced;
        say("state-forced", forced ? "1" : "0");
        say("invocations", std::to_string(p->engine().invocations()));
        say("generated-calls", std::to_string(p->generated_calls()));
        say("generated-ends", std::to_string(p->generated_ends()));
        for (const std::string& e : p->driver_errors()) say("driver-error", e);
    }
    std::size_t written = 0;
    for (const auto& st : m->stats()) written += st.samples.size();
    say("stat-samples", std::to_string(written));
    say("live-processes", std::to_string(m->live_processes()));
    say("logs", std::to_string(net.logs().size()));
    say("done", "1");
    return 0;
}

std::string det_run(std::uint32_t threads) {
    const bulk::Entry& top = bulk::entries().front();
    process::Network net({.seed = 1, .partitions = 2, .threads = threads});
    if (!register_bulk(net)) return "register refused";
    auto env = std::make_shared<apps::AppsEnv>();
    (void)registry::register_all_process_models(net, env);
    const kernel::PartitionId second = top.reaches_static_state ? 0 : 1;
    for (int i = 0; i < 2; ++i) {
        const process::ObjId node = *net.add_node(std::format("node{}", i), i == 0 ? 0 : second);
        process::ModuleAttrs a;
        a.process_model = top.model->name;
        if (!net.add_module(node, "proc", process::ModuleKind::Processor, a)) return "add_module refused";
    }
    const auto r = net.run_until(kRunFor, false);
    return std::format("run {}\n", r ? "ok" : one_line(std::string(process::to_string(r.error())))) + digest(net);
}

int det_mode() {
    say("model", bulk::entries().front().model->name);
    say("det-partitions", bulk::entries().front().reaches_static_state ? "1 (static state)" : "2");
    const std::string one = det_run(1);
    say("det-digest-1", std::format("{:016x} {} bytes", fnv1a(one), one.size()));
    const std::string two = det_run(2);
    say("det-digest-2", std::format("{:016x} {} bytes", fnv1a(two), two.size()));
    say("det-identical", one == two ? "1" : "0");
    if (one != two) {
        // The first line that differs, so the classifier can name it.
        std::size_t i = 0;
        while (i < one.size() && i < two.size() && one[i] == two[i]) ++i;
        const std::size_t start = one.rfind('\n', i == 0 ? 0 : i - 1);
        const std::size_t b = start == std::string::npos ? 0 : start + 1;
        say("det-first-diff-1", one.substr(b, one.find('\n', b) - b));
        say("det-first-diff-2", two.substr(b, two.find('\n', b) - b));
    }
    say("done", "1");
    return 0;
}

}  // namespace

int main(int argc, char** argv) {
    const std::string mode = argc > 1 ? argv[1] : "run";
    if (mode == "run") return run_mode();
    if (mode == "det") return det_mode();
    std::fprintf(stderr, "usage: %s run|det\n", argv[0]);
    return 2;
}

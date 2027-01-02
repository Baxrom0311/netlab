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
//   harness node DEVICES.json
//                  the model in its node: the first device of the document (bulk_import.py
//                  writes the devices that name the model, fewest modules first) that can be
//                  built, every other module as the registry has it or a stand-in refusing by
//                  name (harness_node.hpp, which holds this stage and the alone one)
//   harness node-det DEVICES.json
//                  that device twice, on two partitions where it may be, at 1 and 2 threads
//   harness det-at N
//                  what `det` runs, at N threads only; prints the digest's hash and then the
//                  digest itself, one "BULK digest-line" per line (sim/tools/opnet/bulk/det_sweep.py
//                  compares them across thread counts; finding K166)
//
// Every line it prints starts with "BULK ", so the classifier can tell its report from what the
// model and the product write to stdout.
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <format>
#include <fstream>
#include <memory>
#include <sstream>
#include <string>
#include <vector>

#include "harness_node.hpp"
#include "json_codec.hpp"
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

void say(const std::string& key, const std::string& value) {
    std::printf("BULK %s %s\n", key.c_str(), bulk::one_line(value).c_str());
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

int run_mode() { return bulk::run_alone(bulk::entries().front().model->name, register_bulk, say); }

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
    const auto r = net.run_until(bulk::kRunFor, false);
    return std::format("run {}\n", r ? "ok" : bulk::one_line(std::string(process::to_string(r.error())))) + bulk::digest(net);
}

int det_mode() {
    say("model", bulk::entries().front().model->name);
    say("det-partitions", bulk::entries().front().reaches_static_state ? "1 (static state)" : "2");
    const std::string one = det_run(1);
    say("det-digest-1", std::format("{:016x} {} bytes", bulk::fnv1a(one), one.size()));
    const std::string two = det_run(2);
    say("det-digest-2", std::format("{:016x} {} bytes", bulk::fnv1a(two), two.size()));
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

int det_at_mode(const char* arg) {
    const unsigned long n = std::strtoul(arg, nullptr, 10);
    if (n == 0 || n > 64) {
        std::fprintf(stderr, "det-at: a thread count from 1 to 64, not '%s'\n", arg);
        return 2;
    }
    say("model", bulk::entries().front().model->name);
    say("det-partitions", bulk::entries().front().reaches_static_state ? "1 (static state)" : "2");
    const std::string d = det_run(static_cast<std::uint32_t>(n));
    say(std::format("det-at-{}", n), std::format("{:016x} {} bytes", bulk::fnv1a(d), d.size()));
    std::size_t b = 0;
    while (b < d.size()) {
        std::size_t e = d.find('\n', b);
        if (e == std::string::npos) e = d.size();
        std::printf("BULK digest-line %s\n", d.substr(b, e - b).c_str());
        b = e + 1;
    }
    say("done", "1");
    return 0;
}

// The device document bulk_import.py wrote for the in-node stage, parsed once.
const std::vector<model::Model>& devices_doc(const char* path) {
    static std::vector<model::Model> doc;
    std::ifstream in(path, std::ios::binary);
    std::stringstream ss;
    ss << in.rdbuf();
    auto m = model::json::from_json(ss.str());
    if (!m) {
        say("node-document-refused", std::format("{}: {}", path, m.error().message));
        return doc;
    }
    doc.push_back(std::move(*m));
    return doc;
}

std::vector<const model::NodeModel*> devices_in(const char* path) {
    std::vector<const model::NodeModel*> out;
    for (const auto& d : devices_doc(path))
        for (const auto& nm : d.node_models) out.push_back(&nm);
    return out;
}

int node_mode(const char* path) {
    return bulk::run_in_node(bulk::entries().front().model->name, devices_in(path), register_bulk, say);
}

int node_det_mode(const char* path) {
    const bulk::Entry& top = bulk::entries().front();
    return bulk::node_det(top.model->name, devices_in(path), register_bulk, top.reaches_static_state, say);
}

}  // namespace

int main(int argc, char** argv) {
    const std::string mode = argc > 1 ? argv[1] : "run";
    if (mode == "run") return run_mode();
    if (mode == "det") return det_mode();
    if (mode == "node" && argc > 2) return node_mode(argv[2]);
    if (mode == "node-det" && argc > 2) return node_det_mode(argv[2]);
    if (mode == "det-at" && argc > 2) return det_at_mode(argv[2]);
    std::fprintf(stderr, "usage: %s run|det|det-at N|node DEVICES.json|node-det DEVICES.json\n", argv[0]);
    return 2;
}

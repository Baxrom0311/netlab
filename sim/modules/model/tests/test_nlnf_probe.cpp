// The node and link failure probe (sim/tools/opnet/probes/node-link-fail/) run against OUR kernel:
// two library ethernet_station_adv nodes whose processors and queue all run the probe's own
// process text (tests/nlnf_probe.c), on one 100 Mbit/s link of delay 2^-5 s, with the failures the
// process writes given to the timeline before the run -- the only way this product takes them, and
// the way every such write is checked (the C shim refuses a `condition` write that does not agree).
//
// PROVENANCE: ours. kOurs is what our kernel prints, one block per run letter. The test fails if a
// line moves. When the reference's capture (run.txt) is in the probe's directory, the lines that
// differ are named here with the finding each belongs to.

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <map>
#include <memory>
#include <sstream>
#include <string>
#include <vector>

#include "json_codec.hpp"
#include "netlab/apps/config.hpp"
#include "netlab/ethernet/shared.hpp"
#include "netlab/model/device_instance.hpp"
#include "netlab/model/model.hpp"
#include "netlab/process/fsm.hpp"
#include "netlab/process/module.hpp"
#include "netlab/registry/all_models.hpp"
#include "nlnf_probe.h"
#include "nlnf_probe_ours.hpp"

namespace fs = std::filesystem;
using namespace netlab;
using process::ObjId;

namespace {

std::string slurp(const fs::path& p) {
    std::ifstream in(p, std::ios::binary);
    std::ostringstream s;
    s << in.rdbuf();
    return s.str();
}

model::NodeModel station() {
    const fs::path dir(NLM_DEVICE_LIB_DIR);
    auto m = model::json::from_json(slurp(dir / "ethernet.json"));
    REQUIRE(m.has_value());
    for (const auto& nm : m->node_models)
        if (nm.name == "ethernet_station_adv") return nm;
    FAIL("no ethernet_station_adv in ethernet.json");
    throw;
}

// NLNF<n>P as NLNFmk.em.c writes it: INIT forced, its enter executive the begsim code; IDLE
// unforced, its exit executive the code for every later interrupt; INIT -> IDLE and IDLE -> IDLE
// unconditional; begsim on (the generator sets it on every module it gives the process).
class NlnfProcess final : public process::Process {
public:
    static const process::FsmDef& table() {
        static const process::FsmDef def = [] {
            process::FsmDef d;
            d.model = "nlnf_probe";
            d.initial = "INIT";
            d.states = {{"INIT", true, "init", "", "nlnf_init.c"}, {"IDLE", false, "", "exit", "nlnf_exit.c"}};
            d.transitions = {{"INIT", "IDLE", "", "", "tr_0"}, {"IDLE", "IDLE", "", "", "tr_1"}};
            d.intrpts.begsim = true;
            return d;
        }();
        return def;
    }
    const process::FsmDef& fsm() const override { return table(); }
    void bind(process::Binder& b) override {
        b.exec("init", &NlnfProcess::init);
        b.exec("exit", &NlnfProcess::exit);
    }

private:
    void init() { nlnf_probe_init(); }
    void exit() { nlnf_probe_exit(); }
};

struct ProbeRun {
    std::vector<std::string> lines;
    std::vector<std::string> errors;
    bool ok = false;
};

// The outages each letter's process writes, given to the timeline first.
void give_timeline(process::Network& net, char which, ObjId s0, ObjId s1, ObjId link) {
    (void)s0;
    const auto at = [](double s) { return SimTime::from_seconds(s); };
    switch (which) {
    case 'k':
        REQUIRE(net.fail(s1, at(1.0)).has_value());
        REQUIRE(net.recover(s1, at(2.0)).has_value());
        break;
    case 'e':
    case 'l':
    case 'm':
        for (int k = 1; k <= 5; ++k) {
            const ObjId obj = which == 'e' ? s1 : link;
            REQUIRE(net.fail(obj, at(k)).has_value());
            REQUIRE(net.recover(obj, at(k + 0.5)).has_value());
        }
        break;
    case 'd':
    case 'r':
        // s1 disabled from the start by its node's `condition', as NLNFmk.em.c sets it in the
        // network; no failure. The 'r' run's process enables it at 2 s (code 201).
        net.set_attr(s1, "condition", process::AttrValue{std::int64_t{0}});
        if (which == 'r') REQUIRE(net.recover(s1, at(2.0)).has_value());
        break;
    case 'c':
        // 501 and 505; 502, 503, 504 and 506 change nothing, and the C shim accepts them as such.
        REQUIRE(net.fail(s1, at(1.0)).has_value());
        REQUIRE(net.fail(link, at(1.0)).has_value());
        REQUIRE(net.recover(s1, at(2.0)).has_value());
        REQUIRE(net.recover(link, at(2.0)).has_value());
        break;
    default:
        FAIL("no such run letter");
    }
}

ProbeRun run_probe(char which) {
    std::string buf(1u << 20, '\0');
    nlnf_probe_reset(which, buf.data(), static_cast<int>(buf.size()));
    ProbeRun out;
    {
        process::Network net({.seed = 11});
        auto env = std::make_shared<apps::AppsEnv>();
        const auto reg = registry::register_all_process_models(net, env);
        REQUIRE(reg.refusals.empty());
        ethernet::EthShared shared;
        ethernet::EthShared::install(net, shared);
        REQUIRE(net.models()
                    .add("nlnf_probe", [] { return std::unique_ptr<process::Process>(std::make_unique<NlnfProcess>()); })
                    .has_value());
        model::NodeModel nm = station();
        std::vector<std::string> probe_modules;
        for (auto& m : nm.modules)
            if (m.kind == model::ModuleKind::Processor || m.kind == model::ModuleKind::Queue) {
                m.process_model = "nlnf_probe";
                probe_modules.push_back(m.name);
            }
        REQUIRE(probe_modules.size() == 4);  // eth_mac_intf, bursty_gen, sink, mac: object order (K192)
        auto d0 = model::instantiate_device(net, nm, "s0");
        auto d1 = model::instantiate_device(net, nm, "s1");
        REQUIRE(d0.has_value());
        REQUIRE(d1.has_value());
        process::LinkAttrs la;
        la.data_rate = 1e8;
        la.delay = SimTime::from_seconds(0.03125);
        const auto lk = net.add_link(
            "s0 <-> s1",
            process::LinkEnds{d0->module("hub_tx0"), d0->module("hub_rx0"), d1->module("hub_tx0"), d1->module("hub_rx0")},
            la);
        REQUIRE(lk.has_value());
        for (const auto* d : {&*d0, &*d1})
            for (const auto& name : probe_modules) {
                REQUIRE(net.set_fail_mode(d->module(name), false, process::FailMode::NetworkWide).has_value());
                REQUIRE(net.set_fail_mode(d->module(name), true, process::FailMode::NetworkWide).has_value());
            }
        give_timeline(net, which, d0->node, d1->node, *lk);
        out.ok = net.run_until(SimTime::from_seconds(6.0)).has_value();
        for (const auto& e : net.errors()) out.errors.push_back(e.message);
    }
    std::istringstream in(buf.c_str());
    for (std::string line; std::getline(in, line);)
        if (line.rfind("NLNF ", 0) == 0) out.lines.push_back(line);
    return out;
}

// NLNF_DUMP=<dir> writes each run's lines to <dir>/ours_<letter>.txt, which is how kOurs is made.
void dump(char which, const std::vector<std::string>& lines) {
    const char* dir = std::getenv("NLNF_DUMP");
    if (dir == nullptr) return;
    std::ofstream f(fs::path(dir) / (std::string("ours_") + which + ".txt"));
    for (const auto& l : lines) f << l << '\n';
}

}  // namespace

// The errors each run reports. Every write by s0.mac that changes the object costs the writer its
// own interrupt, reported as the reference reports it (finding K190 (2)): one per write, in the
// order of the writes, a failure's and a recovery's alternating. Run `r`: s1's modules first run
// at its enable, 2 s, so the INIT state's self interrupts for 1.25 and 1.5 are in the past -- the
// reference raises "Cannot schedule event for past time" for exactly these two, after the
// writer's (run-dr.txt :243-258).
std::vector<std::string> expected_errors(char which) {
    const auto writer = [](const char* type) {
        return std::string("s0.mac: ") + type +
               " interrupt not executed: the process is already within an invocation (its own write of the condition)";
    };
    std::vector<std::string> out;
    switch (which) {
    case 'k':
        out = {writer("fail"), writer("recover")};
        break;
    case 'e':
    case 'l':
    case 'm':
        for (int k = 0; k < 5; ++k) {
            out.push_back(writer("fail"));
            out.push_back(writer("recover"));
        }
        break;
    case 'c':
        out = {writer("fail"), writer("fail"), writer("recover"), writer("recover")};
        break;
    case 'r':
        out = {writer("recover"), "s1.mac: interrupt scheduled in the past", "s1.mac: interrupt scheduled in the past"};
        break;
    default:
        break;
    }
    return out;
}

TEST_CASE("the node and link failure probe prints, on our kernel, the lines it is pinned to", "[nlnf]") {
    for (const char which : {'k', 'e', 'l', 'm', 'c', 'd', 'r'}) {
        INFO("run " << which);
        const ProbeRun r = run_probe(which);
        dump(which, r.lines);
        CHECK(r.ok);
        CHECK(r.errors == expected_errors(which));
        const auto it = kOurs.find(which);
        CHECK(it != kOurs.end());  // not REQUIRE: every run is dumped before any is pinned
        if (it != kOurs.end()) CHECK(r.lines == it->second);
    }
}

// Finding K192: a node's modules take begsim and failure interrupts in the node model's object
// order. The reference's lines, run `k` of sim/tools/opnet/probes/node-link-fail/run.txt: the
// begsim interrupts of :266-272 (processors before queues, each in object order) and the failure
// interrupts of :292-298. The failure lines are compared node by node, on the modules the
// reference lists: it interrupts no `mac` of s0, the module that writes the outage (K190).
TEST_CASE("the node and link failure probe's modules take begsim and failure in object order", "[nlnf][order]") {
    const ProbeRun r = run_probe('k');
    const auto field = [](const std::string& l, const std::string& key) {
        const auto at = l.find(" " + key + "=");
        if (at == std::string::npos) return std::string();
        const auto from = at + key.size() + 2;
        return l.substr(from, l.find(' ', from) - from);
    };
    std::vector<std::string> begsim;
    for (const auto& l : r.lines) {
        if (l.rfind("NLNF INIT ", 0) != 0) break;
        begsim.push_back(field(l, "node") + "." + field(l, "module"));
    }
    const std::vector<std::string> ref_begsim = {"s0.eth_mac_intf", "s0.bursty_gen", "s0.sink", "s1.eth_mac_intf",
                                                 "s1.bursty_gen",   "s1.sink",       "s0.mac"};
    CHECK(begsim == ref_begsim);

    const std::map<std::string, std::vector<std::string>> ref_failure = {
        {"s0", {"eth_mac_intf", "bursty_gen", "sink"}},
        {"s1", {"eth_mac_intf", "bursty_gen", "sink", "mac"}}};
    std::map<std::string, std::vector<std::string>> failure;
    for (const auto& l : r.lines) {
        if (l.rfind("NLNF FAILURE ", 0) != 0 || field(l, "t") != "1") continue;
        const auto node = field(l, "node");
        const auto mod = field(l, "module");
        const auto& listed = ref_failure.at(node);
        if (std::find(listed.begin(), listed.end(), mod) != listed.end()) failure[node].push_back(mod);
    }
    CHECK(failure == ref_failure);
}

// Finding K191: op_topo_assoc answers a module's input streams in the node model's object order.
// The reference's lines, run `k` of sim/tools/opnet/probes/node-link-fail/run.txt :317 and :319:
// each `[n]` is the `dest stream` of the i-th input stream op_topo_assoc answers (nlnf_fb.c
// `nlnf_queued`). In ethernet_station_adv.nd.m mac's input streams are objects 28, 31, 54, 57 and
// 60, of dest streams 3, 0, 2, 5 and 4, and eth_mac_intf's objects 34 and 37, of 1 and 0.
TEST_CASE("the node and link failure probe's modules answer their input streams in object order",
          "[nlnf][order]") {
    const ProbeRun r = run_probe('k');
    std::vector<std::string> queued;
    for (const auto& l : r.lines)
        if (l.rfind("NLNF QUEUED ", 0) == 0) queued.push_back(l);
    const std::vector<std::string> reference = {
        "NLNF QUEUED node=s1 module=eth_mac_intf t=2.125 instreams=2 : [1]=empty [0]=waiting",
        "NLNF QUEUED node=s1 module=mac t=2.125 instreams=5 : [3]=empty [0]=empty [2]=empty [5]=empty [4]=empty"};
    CHECK(queued == reference);
}

// Finding K190 (2): the module that writes a `condition` takes no failure or recovery interrupt of
// its own for it, and the reference reports each one it could not execute. Measured on every run:
// s0.mac, network wide like every module of the probe and the writer of every outage, is in no
// FAILURE or RECOVERY line of run.txt or run-dr.txt, and each run ends with one "Unable to execute
// intrpt at process ... Process is already within an invocation" per write that changed the
// object, at the write's time, MOD top.seg.s0.mac, KP op_ima_obj_attr_set: run k 2 (:362-372),
// e 10, l 10, m 10, c 4, d none, r 1 (run-dr.txt :243-246).
TEST_CASE("the node and link failure probe's writer takes no interrupt for its own condition write",
          "[nlnf][k190]") {
    const std::map<char, std::size_t> writes = {{'k', 2}, {'e', 10}, {'l', 10}, {'m', 10}, {'c', 4}, {'d', 0}, {'r', 1}};
    for (const auto& [which, n] : writes) {
        INFO("run " << which);
        const ProbeRun r = run_probe(which);
        std::size_t writer_lines = 0;
        for (const auto& l : r.lines)
            if ((l.rfind("NLNF FAILURE ", 0) == 0 || l.rfind("NLNF RECOVERY ", 0) == 0) &&
                l.find(" node=s0 module=mac ") != std::string::npos)
                ++writer_lines;
        CHECK(writer_lines == 0);
        const auto within = static_cast<std::size_t>(std::count_if(r.errors.begin(), r.errors.end(), [](const std::string& e) {
            return e.rfind("s0.mac: ", 0) == 0 && e.find("already within an invocation") != std::string::npos;
        }));
        CHECK(within == n);
    }
}

// Finding K190 (3): what a `condition` reads around its change. The reference interrupts before it
// disables and after it enables, so in every failure and recovery interrupt the failing object
// still (or already) reads enabled, and a read just before the write answers the old value: every
// FAILURE and RECOVERY line of run.txt and run-dr.txt prints the node's `cond=1` and the link's
// value as it stands (1 in its own interrupts), every WRITE that changes the object prints the
// old value as `before=`, and every WROTE the new one. The four kinds of line are compared with
// the reference's capture as multisets, per run: their order within the instant is K190 (1).
namespace {
std::vector<std::string> reference_lines(char which) {
    const fs::path dir = fs::path(NLM_DEVICE_LIB_DIR) / ".." / ".." / ".." / ".." / "tools" / "opnet" / "probes" / "node-link-fail";
    const bool dr = which == 'd' || which == 'r';
    std::ifstream in(dir / (dr ? "run-dr.txt" : "run.txt"));
    std::vector<std::string> out;
    bool on = false;
    for (std::string l; std::getline(in, l);) {
        // The capture interleaves the probe's lines with the console's error boxes, which are
        // written unbuffered: in runs e, l and m the last line of one box, "| T (3.5), EV (n), ...",
        // is cut after "EV " by the probe's own RECOVERY line (run.txt:569, :849, :1080). The line
        // is the reference's; the box's prefix is not.
        if (const auto at = l.find(", EV NLNF "); l.rfind("| T (", 0) == 0 && at != std::string::npos)
            l = l.substr(at + 5);
        if (l.rfind("=== NLNF", 0) == 0) {
            on = l.find(std::string(" ") + which + " output") != std::string::npos;
            continue;
        }
        if (l.rfind("=== ", 0) == 0) on = false;
        if (on && l.rfind("NLNF ", 0) == 0) out.push_back(l);
    }
    return out;
}
std::vector<std::string> condition_lines(const std::vector<std::string>& lines) {
    std::vector<std::string> out;
    for (const auto& l : lines)
        for (const char* k : {"NLNF WRITE ", "NLNF WROTE ", "NLNF FAILURE ", "NLNF RECOVERY "})
            if (l.rfind(k, 0) == 0) out.push_back(l);
    std::sort(out.begin(), out.end());
    return out;
}
}  // namespace

TEST_CASE("the node and link failure probe reads a condition around its change as the reference does",
          "[nlnf][k190]") {
    for (const char which : {'k', 'e', 'l', 'm', 'c', 'd', 'r'}) {
        INFO("run " << which);
        const auto ref = reference_lines(which);
        REQUIRE(!ref.empty());
        CHECK(condition_lines(run_probe(which).lines) == condition_lines(ref));
    }
}

TEST_CASE("the node and link failure probe prints the same twice", "[nlnf]") {
    const ProbeRun a = run_probe('e');
    const ProbeRun b = run_probe('e');
    CHECK(a.lines == b.lines);
}

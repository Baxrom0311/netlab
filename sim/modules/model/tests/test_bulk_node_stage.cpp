// The bulk import's in-node stage (sim/tools/opnet/bulk/harness_node.hpp), run on a model of this
// test's own: one that fails alone, as a model looking for a neighbour at begsim does, and passes
// in a small device that gives it the neighbour.
//
// PROVENANCE: ours. The stage is the census's (sim/tools/opnet/bulk_import.py measure, which runs
// the same functions in its harness for every reference model that links); this pins what it
// reports: red alone, green in its node, the smallest buildable device chosen and the refused one
// named, a stop charged to the model's own module, to a neighbour, or to a stand-in refusing by
// name, and identical digests at 1 and 2 threads.
#include <algorithm>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include <catch2/catch_test_macros.hpp>

#include "harness_node.hpp"
#include "netlab/model/model.hpp"
#include "netlab/process/kp.hpp"
#include "netlab/process/module.hpp"

namespace {

using namespace netlab;
using Lines = std::vector<std::pair<std::string, std::string>>;

// Looks, at begsim, for a module of its own node whose model's name begins "nc_partner". None:
// it ends the simulation, which is what a reference model finding no neighbour does. One that is
// "nc_partner_missing": it sends it a remote interrupt, as a model talking to its neighbour does.
class NeedsPartner final : public process::Process {
public:
    NeedsPartner() {
        def_.model = "nc_needs_partner";
        def_.initial = "init";
        def_.states = {{"init", true, "init", "", ""}, {"wait", false, "", "", ""}};
        def_.transitions = {{"init", "wait", "", "", "tr_0"}, {"wait", "wait", "", "", "tr_1"}};
        def_.intrpts.begsim = true;
    }
    const process::FsmDef& fsm() const override { return def_; }
    void bind(process::Binder& b) override { b.exec("init", &NeedsPartner::init); }

private:
    void init() {
        process::Network& net = module().network();
        process::ObjId partner = process::kInvalidObjId;
        std::string partner_model;
        for (const auto& m : net.modules()) {
            if (m->node() != module().node() || m->objid() == module().objid()) continue;
            if (m->attrs().process_model.rfind("nc_partner", 0) == 0) {
                partner = m->objid();
                partner_model = m->attrs().process_model;
            }
        }
        if (partner == process::kInvalidObjId) {
            net.end_simulation(module().objid(), "nc_needs_partner: no partner in my node", intrpt().time);
            return;
        }
        if (partner_model == "nc_partner_missing") (void)process::kp::op_intrpt_schedule_remote(intrpt().time, 7, partner);
    }
    process::FsmDef def_;
};

// A partner that waits and does nothing.
class Partner final : public process::Process {
public:
    Partner() {
        def_.model = "nc_partner";
        def_.initial = "wait";
        def_.states = {{"wait", false, "", "", ""}};
        def_.transitions = {{"wait", "wait", "", "", "tr_0"}};
    }
    const process::FsmDef& fsm() const override { return def_; }
    void bind(process::Binder&) override {}

private:
    process::FsmDef def_;
};

bool register_test_models(process::Network& net) {
    return net.models().add<NeedsPartner>("nc_needs_partner").has_value() &&
           net.models().add<Partner>("nc_partner").has_value();
}

model::Module processor(std::string name, std::string pm) {
    model::Module m;
    m.name = std::move(name);
    m.kind = model::ModuleKind::Processor;
    m.process_model = std::move(pm);
    return m;
}

model::Module other_kind(std::string name) {
    model::Module m;
    m.name = std::move(name);
    m.kind = model::ModuleKind::Other;  // an antenna is one: process::Network cannot host it
    return m;
}

model::NodeModel device(std::string name, std::vector<model::Module> modules) {
    model::NodeModel nm;
    nm.name = std::move(name);
    nm.modules = std::move(modules);
    return nm;
}

const std::string* find(const Lines& lines, std::string_view key) {
    for (const auto& [k, v] : lines)
        if (k == key) return &v;
    return nullptr;
}

std::vector<std::string> all(const Lines& lines, std::string_view key) {
    std::vector<std::string> out;
    for (const auto& [k, v] : lines)
        if (k == key) out.push_back(v);
    return out;
}

bulk::Say collect(Lines& into) {
    return [&into](const std::string& k, const std::string& v) { into.emplace_back(k, v); };
}

// The smallest device that names the model, but one the mapping refuses: a module of a kind the
// network cannot host.
const model::NodeModel kRefusedSmall = device("nc_dev_refused", {processor("proc", "nc_needs_partner"),
                                                                 other_kind("ant")});
const model::NodeModel kSmall = device("nc_dev_small", {processor("proc", "nc_needs_partner"), processor("partner", "nc_partner")});
const model::NodeModel kLarger = device("nc_dev_larger", {processor("proc", "nc_needs_partner"), processor("partner", "nc_partner"),
                                                          processor("spare", "nc_partner")});

}  // namespace

TEST_CASE("the in-node stage: red alone, green in the smallest buildable device", "[bulk][node]") {
    Lines alone;
    REQUIRE(bulk::run_alone("nc_needs_partner", register_test_models, collect(alone)) == 0);
    REQUIRE(find(alone, "sim-ended") != nullptr);
    CHECK(*find(alone, "sim-ended") == "1");
    REQUIRE(find(alone, "end-message") != nullptr);
    CHECK(find(alone, "end-message")->find("no partner in my node") != std::string::npos);

    Lines node;
    REQUIRE(bulk::run_in_node("nc_needs_partner", {&kRefusedSmall, &kSmall, &kLarger}, register_test_models,
                              collect(node)) == 0);
    // The refused device is named and skipped; the smaller of the two buildable ones is used.
    const auto skipped = all(node, "node-skipped");
    REQUIRE(skipped.size() == 1);
    CHECK(skipped[0].rfind("nc_dev_refused: module 'ant' is of a kind", 0) == 0);
    REQUIRE(find(node, "node-device") != nullptr);
    CHECK(*find(node, "node-device") == "nc_dev_small 2");
    CHECK(all(node, "node-standin").empty());
    CHECK(all(node, "node-error").empty());
    CHECK(all(node, "node-end").empty());
    CHECK(*find(node, "run-ok") == "1");
    CHECK(*find(node, "sim-ended") == "0");
    CHECK(*find(node, "node-modules") == "1");
    CHECK(*find(node, "state") == "wait");
    CHECK(*find(node, "state-forced") == "0");
    CHECK(*find(node, "invocations") != "0");
    CHECK(*find(node, "done") == "1");

    Lines det;
    REQUIRE(bulk::node_det("nc_needs_partner", {&kRefusedSmall, &kSmall}, register_test_models, false, collect(det)) == 0);
    CHECK(*find(det, "det-partitions") == "2");
    CHECK(*find(det, "det-identical") == "1");
}

TEST_CASE("the in-node stage charges a stop to the module that raised it", "[bulk][node]") {
    SECTION("a stand-in for a model nothing registers refuses by name when it is sent an interrupt") {
        const model::NodeModel d = device("nc_dev_missing", {processor("proc", "nc_needs_partner"),
                                                             processor("partner", "nc_partner_missing")});
        Lines node;
        REQUIRE(bulk::run_in_node("nc_needs_partner", {&d}, register_test_models, collect(node)) == 0);
        CHECK(all(node, "node-standin") == std::vector<std::string>{"partner nc_partner_missing"});
        const auto errors = all(node, "node-error");
        REQUIRE(errors.size() == 1);
        CHECK(errors[0].find(" neighbour-refusal partner nc_partner_missing refused by name: no model "
                             "'nc_partner_missing' is registered") != std::string::npos);
        CHECK(*find(node, "sim-ended") == "0");
    }
    SECTION("the model's own end, in a node whose other module is not its partner") {
        const model::NodeModel d = device("nc_dev_no_partner", {processor("proc", "nc_needs_partner"),
                                                                processor("other", "nc_not_a_partner")});
        Lines node;
        REQUIRE(bulk::run_in_node("nc_needs_partner", {&d}, register_test_models, collect(node)) == 0);
        const auto ends = all(node, "node-end");
        REQUIRE(ends.size() == 1);
        CHECK(ends[0].find(" own proc nc_needs_partner nc_needs_partner: no partner in my node") != std::string::npos);
        // The stand-in was never sent anything, so it reported nothing.
        CHECK(all(node, "node-error").empty());
    }
    SECTION("no device at all") {
        Lines node;
        REQUIRE(bulk::run_in_node("nc_needs_partner", {&kRefusedSmall}, register_test_models, collect(node)) == 0);
        REQUIRE(find(node, "node-no-device") != nullptr);
        CHECK(*find(node, "node-no-device") == "every device that names it is refused");
    }
}

// The cross-model half of finding K50 (sim/docs/process.md 8.3b; src/ref_shared_state.cpp): two
// DIFFERENT reference models that reach one network-wide C object are refused, by name and
// before the run, when they run in two partitions. PROVENANCE: ours.
#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cstdint>
#include <map>
#include <set>
#include <string>
#include <string_view>
#include <vector>

#include "../src/ref_shared_state.hpp"
#include "netlab/process/confinement.hpp"
#include "netlab/process/module.hpp"
#include "netlab/refport/ref_process.hpp"

using namespace netlab;
using namespace netlab::process;

namespace {

// dist_source and simple_jammer_source share oms_dist_support.ex.c's distribution-handle cache
// (oms_dist_load writes it for every distribution either loads). The jammer starts at 10 s, past
// every run here, so all it does is initialise.
struct Pair {
    ObjId dist = kInvalidObjId, jammer = kInvalidObjId;
};
Pair build(Network& net, kernel::PartitionId dist_part, kernel::PartitionId jammer_part) {
    REQUIRE(refport::register_ref_models(net.models()).has_value());
    Pair p;
    ModuleAttrs a;
    a.process_model = "dist_source";
    p.dist = *net.add_module(*net.add_node("source", dist_part), "proc", ModuleKind::Processor, a);
    a.process_model = "simple_jammer_source";
    p.jammer = *net.add_module(*net.add_node("jammer", jammer_part), "proc", ModuleKind::Processor, a);
    return p;
}

std::vector<Sample> outcomes(std::uint32_t partitions, std::uint32_t threads) {
    Network net({.seed = 3, .partitions = partitions, .threads = threads});
    const Pair p = build(net, 0, 0);
    REQUIRE(net.run_until(SimTime::from_seconds(5)).has_value());
    CHECK(net.errors().empty());
    const auto* s = net.local_stat(p.dist, "Distribution.Distribution Outcomes", 0);
    REQUIRE(s != nullptr);
    return *s;
}

}  // namespace

TEST_CASE("the shared objects are the audit's, and every model of one is confined on its own", "[refport][K50]") {
    std::map<std::string, int> wide;
#define NETLAB_REF_MODEL_STATE(name, objects) wide[name] = objects;
#include "../src/ref_network_wide_models.inc"
#undef NETLAB_REF_MODEL_STATE
    const auto& shared = refport::shared_objects();
    const auto& groups = refport::shared_state_groups();
    REQUIRE(!shared.empty());
    REQUIRE(!groups.empty());
    std::set<std::string_view> grouped;
    for (const auto& g : groups)
        for (std::string_view m : g) CHECK(grouped.insert(m).second);  // a model is in one group
    for (const auto& s : shared) {
        INFO(s.object);
        CHECK(s.models.size() >= 2);
        REQUIRE(s.group >= 1);
        REQUIRE(static_cast<std::size_t>(s.group) <= groups.size());
        const auto& g = groups[static_cast<std::size_t>(s.group - 1)];
        for (std::string_view m : s.models) {
            CHECK(wide[std::string(m)] > 0);  // a shared object is a network-wide one
            CHECK(std::find(g.begin(), g.end(), m) != g.end());
        }
    }
    const auto find = [&](std::string_view object) {
        return std::find_if(shared.begin(), shared.end(), [&](const auto& s) { return s.object == object; });
    };
    const auto dist = find("oms_dist_support.ex.c:known_dist_handle_mapping");
    REQUIRE(dist != shared.end());
    CHECK(std::find(dist->models.begin(), dist->models.end(), "dist_source") != dist->models.end());
    CHECK(std::find(dist->models.begin(), dist->models.end(), "simple_jammer_source") != dist->models.end());
    // Written during the run by the ATM configuration node and read by the switches' call set-up:
    // `network` since 2026-12-29 (ref_state_kinds.tsv), and so shared between the two readers.
    // Since sim/atm-spvc the writer is ported too: atm_spvx_conf sets it
    // (ref/src/atm_spvx_conf.pr.c:793), and the two models that create it reach the object through
    // it: the configuration node, and call control, which creates the parser when there is no node.
    const auto routes = find("ams_atm_global_support.ex.c:atm_vc_record_routes");
    REQUIRE(routes != shared.end());
    CHECK(routes->models == std::vector<std::string_view>{"ams_atm_call_control", "ams_atm_call_src_v3",
                                                          "ams_atm_signaling", "atm_spvx_conf",
                                                          "oms_atm_spvx_conf"});
}

TEST_CASE("every shared object is a confinement the partitioners honour", "[refport][K50]") {
    // sim/docs/process.md 8.3b and 8.3c: one constraint per object, with the object's models, so a
    // network built from a document keeps the nodes of those models in one partition.
    ProcessModelRegistry reg;
    REQUIRE(refport::register_ref_models(reg).has_value());
    for (const auto& s : refport::shared_objects()) {
        INFO(s.object);
        std::vector<std::string> models(s.models.begin(), s.models.end());
        std::sort(models.begin(), models.end());
        const bool found = std::any_of(reg.confinements().begin(), reg.confinements().end(), [&](const auto& c) {
            return c.models == models && c.what.starts_with(std::string(s.object) + " is one C object shared by ");
        });
        CHECK(found);
    }
    // Two nodes of two models that share the distribution-handle cache are one group; a node of a
    // model no constraint names is its own.
    const std::vector<std::vector<std::string>> nodes = {
        {"dist_source"}, {"test_unconfined_model"}, {"simple_jammer_source"}};
    const auto g = confinement_groups(reg, nodes);
    REQUIRE(g.group.size() == 3);
    CHECK(g.group[0] == 0);
    CHECK(g.group[1] == 1);
    CHECK(g.group[2] == 0);
}

TEST_CASE("two models that share an object in two partitions are named before the run", "[refport][K50]") {
    {
        Network net({.seed = 3, .partitions = 2});
        build(net, 0, 1);
        CHECK(refport::shared_state_conflict(net) ==
              "dist_source and simple_jammer_source share oms_dist_support.ex.c:known_dist_handle_mapping in two "
              "partitions: source.proc in partition 0, jammer.proc in partition 1 (shared-state group 1 of " +
                  std::to_string(refport::shared_state_groups().at(0).size()) +
                  " models; the reference keeps the object as one C object for the whole network)");
    }
    {
        Network net({.seed = 3, .partitions = 2});
        build(net, 1, 1);
        CHECK(refport::shared_state_conflict(net).empty());
    }
    {
        // One model in two partitions is the per-model refusal's (refport_fsm.cpp), not this one's.
        Network net({.seed = 3, .partitions = 2});
        build(net, 0, 1);
        ModuleAttrs a;
        a.process_model = "dist_source";
        (void)*net.add_module(*net.add_node("source2", 1), "proc", ModuleKind::Processor, a);
        CHECK(refport::shared_state_conflict(net).empty());
    }
}

TEST_CASE("the same two models in one partition run, and give one result at 1, 2 and 4 threads",
          "[refport][K50][determinism]") {
    const auto base = outcomes(1, 1);
    REQUIRE(base.size() == 10000);
    for (std::uint32_t threads : {2u, 4u}) {
        INFO("threads " << threads);
        CHECK(outcomes(4, threads) == base);
    }
}

TEST_CASE("two models that share an object in two partitions abort before the run", "[.shared_state_split_abort]") {
    Network net({.seed = 3, .partitions = 2, .threads = 2});
    build(net, 0, 1);
    (void)net.run_until(SimTime::from_seconds(1));
    FAIL("the run returned; it should have been refused");
}

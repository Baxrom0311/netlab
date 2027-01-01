// A model file on the process graph: what `netlab run` does for a network of FSM process models.
//
// These cases are deliberately about the INSTANTIATOR and not about the CLI: the CLI's own path is
// covered by cli/tests, and everything that can go wrong with a model file goes wrong here first.
#include <catch2/catch_test_macros.hpp>

#include <map>
#include <set>
#include <string>
#include <algorithm>
#include <tuple>
#include <utility>
#include <vector>

#include "netlab/registry/instantiate.hpp"

using namespace netlab;
using namespace netlab::registry;

// dist_source (the [confinement] cases) allocates its per-row parameter array once, in
// dist_source_sv_init (refport/ref/src/dist_source.pr.c:137), and its termination block is empty;
// validate/src/main.cpp suppresses the same procedure for the same reason. Named by procedure, so
// an allocation of ours is still checked. MEASURED 2026-12-31 without it on d5af03fb (GCC 15.2
// Debug, ASan): 192 bytes in 8 allocations over this file's [confinement] cases.
extern "C" const char* __lsan_default_suppressions();
extern "C" const char* __lsan_default_suppressions() { return "leak:dist_source_sv_init\n"; }

namespace {

model::Value dbl(double v) {
    model::Value x;
    x.kind = model::ValueKind::Double;
    x.d = v;
    return x;
}
model::Value str(std::string v) {
    model::Value x;
    x.kind = model::ValueKind::String;
    x.s = std::move(v);
    return x;
}

// A source node and a sink node, joined by one inter-node stream. `simple_source` and `sink` are
// both the reference's own models, so this is a real network and not a fixture.
model::Model two_nodes(SimTime delay = SimTime::from_seconds(1e-6)) {
    model::Model m;
    m.name = "src-to-sink";
    m.format_minor = model::kFormatMinor;
    model::NodeModel src;
    src.name = "src_node";
    src.modules.push_back(model::Module{
        "gen", model::ModuleKind::Processor, "simple_source",
        {model::NamedValue{"Packet Interarrival Time", str("constant (0.01)")},
         model::NamedValue{"Packet Size", str("constant (1024)")},
         model::NamedValue{"Start Time", dbl(0.0)}}});
    model::NodeModel snk;
    snk.name = "sink_node";
    snk.modules.push_back(model::Module{"snk", model::ModuleKind::Processor, "sink", {}});
    m.node_models = {src, snk};
    m.nodes = {model::Node{"s", "", "src_node", 0, 0, {}}, model::Node{"d", "", "sink_node", 0, 0, {}}};
    m.streams.push_back(model::Stream{"s-d", "s", "gen", 0, "d", "snk", 0, delay, false});
    model::Scenario sc;
    sc.name = "one";
    sc.seed = 3;
    sc.duration = SimTime::from_seconds(1.0);
    m.scenarios = {sc};
    return m;
}

model::Value integer(std::int64_t v) {
    model::Value x;
    x.kind = model::ValueKind::Int;
    x.i = v;
    return x;
}

// A node running the reference's `dist_source`, which keeps network-wide state in a file-scope
// variable and is therefore confined to one partition (finding K50): one row, `samples` draws of
// an exponential of mean `mean` at time 0.
model::NodeModel dist_node(const std::string& name, double mean, std::int64_t samples = 200) {
    model::Value row;
    row.kind = model::ValueKind::Compound;
    row.fields = {model::NamedValue{"Distribution Parameters", str("exponential (" + std::to_string(mean) + ")")},
                  model::NamedValue{"Restriction on Outcome Values", integer(2)}};
    model::Value rows;
    rows.kind = model::ValueKind::List;
    rows.items = {row};
    model::NodeModel nm;
    nm.name = name;
    nm.modules.push_back(model::Module{"dist_source", model::ModuleKind::Processor, "dist_source",
                                       {model::NamedValue{"Number of Samples/Distribution", integer(samples)},
                                        model::NamedValue{"Distribution Specification", rows}}});
    return nm;
}

// Two source-to-sink pairs a microsecond apart, which any partitioning may split, and two
// dist_source nodes placed so that the round-robin of the file order would put them in
// different partitions: dA, s, d, dB, s2, d2. Until 2026-12-31 that network was refused at the
// first invocation of dist_source at --partitions 2 or more.
model::Model confined_mix() {
    model::Model m = two_nodes();
    m.name = "confined-mix";
    m.node_models.push_back(dist_node("dist_a", 1.0));
    m.node_models.push_back(dist_node("dist_b", 2.0));
    m.nodes.insert(m.nodes.begin(), model::Node{"dA", "", "dist_a", 0, 0, {}});
    m.nodes.push_back(model::Node{"dB", "", "dist_b", 0, 0, {}});
    m.nodes.push_back(model::Node{"s2", "", "src_node", 0, 0, {}});
    m.nodes.push_back(model::Node{"d2", "", "sink_node", 0, 0, {}});
    m.streams.push_back(model::Stream{"s2-d2", "s2", "gen", 0, "d2", "snk", 0, SimTime::from_seconds(1e-6), false});
    return m;
}

std::map<std::string, std::uint32_t> partition_of_nodes(const Instance& inst, const model::Model& m) {
    std::map<std::string, std::uint32_t> out;
    for (std::size_t i = 0; i < m.nodes.size(); ++i)
        out[m.nodes[i].name] = static_cast<std::uint32_t>(inst.network->partition_of_node(inst.nodes[i]));
    return out;
}

}  // namespace

TEST_CASE("the graph a model runs on comes from the model, not from a flag", "[registry][graph]") {
    model::Model m = two_nodes();
    CHECK(graph_of(m) == Graph::Process);
    model::Model links;
    links.links.push_back(model::Link{"l", "lm", "a", "b", "", "", {}});
    CHECK(graph_of(links) == Graph::Netmodel);
    // A model with no connectivity at all is netmodel's, which is where it always went.
    CHECK(graph_of(model::Model{}) == Graph::Netmodel);
    model::Model both = m;
    both.links.push_back(model::Link{"l", "lm", "s", "d", "", "", {}});
    CHECK(graph_of(both) == Graph::Both);
}

TEST_CASE("a model with both links and inter-node streams is refused, not half-run",
          "[registry][graph]") {
    model::Model both = two_nodes();
    both.links.push_back(model::Link{"l", "lm", "s", "d", "", "", {}});
    const auto r = instantiate(both, "", InstantiateOptions{});
    REQUIRE_FALSE(r.has_value());
    CHECK(r.error().find("both links and inter-node streams") != std::string::npos);
}

// Finding W63: the document's placement on the earth reaches the top object, where the radio medium
// and op_ima_obj_pos_get read it; a document without one leaves the top object without one.
TEST_CASE("the document's placement on the earth goes onto the top object", "[registry][graph]") {
    auto m = two_nodes();
    auto plain = instantiate(m, "", InstantiateOptions{.seed = 3});
    REQUIRE(plain.has_value());
    CHECK_FALSE(plain->network->attr(0, "corner latitude").has_value());
    m.extensions.push_back(model::NamedValue{"corner latitude", model::Value::real(25.11876379690947)});
    m.extensions.push_back(model::NamedValue{"corner longitude", model::Value::real(-53.55189845474614)});
    auto placed = instantiate(m, "", InstantiateOptions{.seed = 3});
    REQUIRE(placed.has_value());
    const auto lat = placed->network->attr(0, "corner latitude");
    const auto lon = placed->network->attr(0, "corner longitude");
    REQUIRE(lat.has_value());
    REQUIRE(lon.has_value());
    CHECK(std::get<double>(*lat) == 25.11876379690947);
    CHECK(std::get<double>(*lon) == -53.55189845474614);
    CHECK_FALSE(placed->network->attr(0, "grid unit").has_value());
}

TEST_CASE("a network of FSM process models instantiates and runs", "[registry][graph]") {
    // The whole point of the round: these models have no netmodel::ProcessFactory and never will,
    // and on this graph they do not need one.
    auto inst = instantiate(two_nodes(), "", InstantiateOptions{.seed = 3});
    REQUIRE(inst.has_value());
    CHECK(inst->nodes.size() == 2);
    CHECK(inst->modules == 2);
    CHECK(inst->streams == 1);
    CHECK(inst->inert.empty());
    REQUIRE(inst->network != nullptr);
    REQUIRE(inst->network->run_until(SimTime::from_seconds(1.0)));
    CHECK(inst->network->errors().empty());
    // 100 packets at 0.01 s, generated and delivered, plus the begsim and endsim of two modules.
    CHECK(inst->network->sim().events_executed() > 150);
}

TEST_CASE("the result is byte-identical across partitionings and thread counts",
          "[registry][graph][determinism]") {
    // The contract. Two nodes a microsecond apart can be split, so this really does exercise two
    // partitions rather than reporting one and passing.
    auto run = [](std::uint32_t parts, std::uint32_t threads) {
        auto inst = instantiate(two_nodes(), "", InstantiateOptions{.seed = 3, .partitions = parts, .threads = threads});
        REQUIRE(inst.has_value());
        // A GREEN TEST THAT CANNOT GO RED IS NOT EVIDENCE. The configuration is asserted to be the
        // one asked for before anything is compared: a comparison across twelve runs that all
        // silently collapsed to one partition and one thread would pass without ever having
        // exercised the thing it claims to measure.
        REQUIRE(inst->partitions == std::min<std::uint32_t>(parts, 2));  // two nodes, so at most 2
        REQUIRE(inst->network->run_until(SimTime::from_seconds(1.0)));
        REQUIRE(inst->network->sim().effective_threads() == std::min(threads, inst->partitions));
        // EVERY SAMPLE of every statistic of every module, in object order -- not just the final
        // values, which a run that produced them in a different order could still match. This is
        // what the results file is written from.
        std::vector<std::tuple<std::string, double, std::vector<process::Sample>>> out;
        for (const process::ObjType t : {process::ObjType::Processor, process::ObjType::Queue})
            for (const process::ObjId id : inst->network->objects_of(t))
                if (const process::ProcessorModule* mod = inst->network->module(id))
                    for (const auto& st : mod->stats()) out.emplace_back(st.name, st.last, st.samples);
        return std::pair{out, inst->network->sim().events_executed()};
    };
    const auto base = run(1, 1);
    CHECK_FALSE(base.first.empty());
    std::size_t compared = 0;
    for (const std::uint32_t p : {1u, 2u})
        for (const std::uint32_t t : {1u, 2u, 4u}) {
            INFO("partitions " << p << ", threads " << t);
            const auto r = run(p, t);
            CHECK(r.first == base.first);
            CHECK(r.second == base.second);
            ++compared;
        }
    CHECK(compared == 6);
}

TEST_CASE("a zero-delay stream pins its two nodes into one partition rather than being refused",
          "[registry][graph]") {
    // The delay IS the kernel's lookahead, so the kernel cannot carry a zero-delay stream across a
    // boundary. Refusing the model would make a legal one unrunnable at --partitions 2; grouping
    // the nodes keeps the results identical for every requested count, which is the contract.
    auto inst = instantiate(two_nodes(SimTime{}), "", InstantiateOptions{.seed = 3, .partitions = 4});
    REQUIRE(inst.has_value());
    CHECK(inst->partitions == 1);
    CHECK(inst->streams == 1);
    REQUIRE(inst->network->run_until(SimTime::from_seconds(1.0)));
    CHECK(inst->network->errors().empty());
    // And a stream the kernel CAN carry is allowed to split them.
    auto split = instantiate(two_nodes(), "", InstantiateOptions{.seed = 3, .partitions = 2});
    REQUIRE(split.has_value());
    CHECK(split->partitions == 2);
}

TEST_CASE("an attribute of the wrong kind is refused rather than left to run away",
          "[registry][graph][attrs]") {
    // Found by running this instantiator on 2026-12-21. `simple_source` declares its interarrival
    // as a DISTRIBUTION STRING ("constant (1.0)"); set from a number, the model read no
    // distribution, took zero, and generated packets forever at one simulation time. An unbounded
    // run, not an error, and process::AttrValue is a variant so nothing downstream could tell.
    model::Model m = two_nodes();
    m.node_models[0].modules[0].attrs[0].value = dbl(0.01);
    const auto r = instantiate(m, "", InstantiateOptions{});
    REQUIRE_FALSE(r.has_value());
    CHECK(r.error().find("Packet Interarrival Time") != std::string::npos);
    CHECK(r.error().find("declared as a string") != std::string::npos);
    // An integer where a number is declared is NOT a mismatch: every attribute in this product
    // reads either through process::attr_as_double.
    model::Model ok = two_nodes();
    model::Value i;
    i.kind = model::ValueKind::Int;
    i.i = 0;
    ok.node_models[0].modules[0].attrs[2].value = i;  // Start Time, declared as a number
    CHECK(instantiate(ok, "", InstantiateOptions{}).has_value());
}

TEST_CASE("a module this build has no process model for is named, and only skipped when asked",
          "[registry][graph]") {
    model::Model m = two_nodes();
    m.node_models[1].modules[0].process_model = "no_such_model_v9";
    const auto strict = instantiate(m, "", InstantiateOptions{});
    REQUIRE_FALSE(strict.has_value());
    CHECK(strict.error().find("no_such_model_v9") != std::string::npos);

    auto lax = instantiate(m, "", InstantiateOptions{.allow_missing_processes = true});
    REQUIRE(lax.has_value());
    REQUIRE(lax->inert.size() == 1);
    CHECK(lax->inert[0].node == "d");
    CHECK(lax->inert[0].module == "snk");
    CHECK(lax->modules == 1);
    // The stream to a module that was left out is left out with it, rather than refused: the
    // model is honestly reported as partly inert and still runs.
    CHECK(lax->streams == 0);
}

TEST_CASE("a transceiver in a node model is refused on this graph, by name", "[registry][graph]") {
    // process::ModuleKind is {Processor, Queue}. A transmitter is what a LINK terminates on, and a
    // model that carries one has confused the two kinds of connectivity.
    model::Model m = two_nodes();
    m.node_models[1].modules[0].kind = model::ModuleKind::Transmitter;
    const auto r = instantiate(m, "", InstantiateOptions{});
    REQUIRE_FALSE(r.has_value());
    CHECK(r.error().find("no transmitters or receivers") != std::string::npos);
}

TEST_CASE("an unknown scenario and an unknown node model are both refused with the name",
          "[registry][graph]") {
    CHECK_FALSE(instantiate(two_nodes(), "nope", InstantiateOptions{}).has_value());
    model::Model m = two_nodes();
    m.nodes[0].node_model = "no_such_node_model";
    const auto r = instantiate(m, "", InstantiateOptions{});
    REQUIRE_FALSE(r.has_value());
    CHECK(r.error().find("no_such_node_model") != std::string::npos);
}

TEST_CASE("the partition assignment is a property of the file, not of the machine",
          "[registry][graph][determinism]") {
    // Round-robin over the node order in the FILE. Asserted because an assignment that depended on
    // anything else -- a hash, an address, the order a map happened to iterate -- would make the
    // determinism case above pass while still being wrong for a larger model.
    model::Model m = two_nodes();
    for (int i = 0; i < 4; ++i) {
        model::NodeModel nm;
        nm.name = "n" + std::to_string(i);
        nm.modules.push_back(model::Module{"snk", model::ModuleKind::Processor, "sink", {}});
        m.node_models.push_back(nm);
        m.nodes.push_back(model::Node{"extra" + std::to_string(i), "", nm.name, 0, 0, {}});
    }
    auto a = instantiate(m, "", InstantiateOptions{.partitions = 3});
    auto b = instantiate(m, "", InstantiateOptions{.partitions = 3});
    REQUIRE(a.has_value());
    REQUIRE(b.has_value());
    CHECK(a->partitions == 3);
    CHECK(a->nodes == b->nodes);
}

TEST_CASE("a compound or list attribute becomes the objects a model reads, and a stream keeps its own",
          "[registry][graph][attrs]") {
    // Format minor 4 (sim/docs/ns3dev.md, "A network document"). Until then a Compound or List
    // value was skipped, so no document could give the IP layer its interfaces.
    model::Model m = two_nodes();
    auto integer = [](std::int64_t v) {
        model::Value x;
        x.kind = model::ValueKind::Int;
        x.i = v;
        return x;
    };
    auto compound = [](std::vector<model::NamedValue> f) {
        model::Value x;
        x.kind = model::ValueKind::Compound;
        x.fields = std::move(f);
        return x;
    };
    auto list = [](std::vector<model::Value> v) {
        model::Value x;
        x.kind = model::ValueKind::List;
        x.items = std::move(v);
        return x;
    };
    // `sink` declares neither attribute, so both are written as the file says.
    m.node_models[1].modules[0].attrs = {
        {"params", compound({{"Mode", str("fast")}, {"Rows", list({compound({{"a", integer(1)}}),
                                                                   compound({{"a", integer(2)}})})}})},
        {"vector", list({dbl(1.0), dbl(2.0)})}};
    m.streams[0].attrs = {{"ip addr index", integer(4)}};
    const auto r = instantiate(m, "", InstantiateOptions{});
    REQUIRE(r.has_value());
    const process::Network& net = *r->network;
    const process::ObjId snk = *net.find_child(r->nodes[1], process::ObjType::Processor, "snk");
    const auto params = net.attr(snk, "params");
    REQUIRE(params.has_value());
    const process::ObjId p = std::get<process::ObjId>(*params);
    CHECK(std::get<std::string>(*net.attr(p, "Mode")) == "fast");
    const process::ObjId rows = std::get<process::ObjId>(*net.attr(p, "Rows"));
    REQUIRE(net.object(rows).children.size() == 2);
    CHECK(std::get<std::int64_t>(*net.attr(net.object(rows).children[1], "a")) == 2);
    // A list of plain values has no object to become, and is skipped as before.
    CHECK_FALSE(net.attr_exists(snk, "vector"));
    const auto streams = net.objects_of(process::ObjType::Stream);
    REQUIRE(streams.size() == 1);
    CHECK(std::get<std::int64_t>(*net.attr(streams[0], "ip addr index")) == 4);
}

TEST_CASE("a confined model's nodes are laid out in one partition, and the rest spread as before",
          "[registry][graph][confinement]") {
    // sim/docs/process.md 8.3c. Round-robin alone puts dA in 0 and dB in 1 at --partitions 2,
    // which the reference's dist_source cannot run in (finding K50): until 2026-12-31 the run
    // aborted at its first invocation. The partitioner now joins every node holding a module of a
    // confined model, then deals the groups as before.
    const model::Model m = confined_mix();
    auto two = instantiate(m, "", InstantiateOptions{.seed = 3, .partitions = 2});
    REQUIRE(two.has_value());
    const auto p2 = partition_of_nodes(*two, m);
    CHECK(p2.at("dA") == p2.at("dB"));
    CHECK(p2 == std::map<std::string, std::uint32_t>{{"dA", 0}, {"s", 1}, {"d", 0}, {"dB", 0}, {"s2", 1}, {"d2", 0}});
    CHECK(two->partitions == 2);
    auto four = instantiate(m, "", InstantiateOptions{.seed = 3, .partitions = 4});
    REQUIRE(four.has_value());
    CHECK(partition_of_nodes(*four, m) ==
          std::map<std::string, std::uint32_t>{{"dA", 0}, {"s", 1}, {"d", 2}, {"dB", 0}, {"s2", 3}, {"d2", 0}});
    CHECK(four->partitions == 4);
    // Six nodes, five groups: at --partitions 6 confinement costs one.
    auto six = instantiate(m, "", InstantiateOptions{.seed = 3, .partitions = 6});
    REQUIRE(six.has_value());
    CHECK(six->partitions == 5);
}

TEST_CASE("a network holding a confined model runs bit-identically at every partitioning and thread count",
          "[registry][graph][confinement][determinism]") {
    // The red test of the branch: refused at --partitions 2 and 4 on main, run here, and the same
    // samples in the same order as the unpartitioned run.
    const model::Model m = confined_mix();
    auto run = [&m](std::uint32_t parts, std::uint32_t threads) {
        auto inst = instantiate(m, "", InstantiateOptions{.seed = 3, .partitions = parts, .threads = threads});
        REQUIRE(inst.has_value());
        REQUIRE(inst->partitions == parts);  // the layout really is the one asked for
        const auto where = partition_of_nodes(*inst, m);
        REQUIRE(where.at("dA") == where.at("dB"));
        REQUIRE(inst->network->run_until(SimTime::from_seconds(1.0)));
        REQUIRE(inst->network->errors().empty());
        REQUIRE(inst->network->sim().effective_threads() == std::min(threads, parts));
        std::vector<std::tuple<std::string, std::string, double, std::vector<process::Sample>>> out;
        for (const process::ObjType t : {process::ObjType::Processor, process::ObjType::Queue})
            for (const process::ObjId id : inst->network->objects_of(t))
                if (const process::ProcessorModule* mod = inst->network->module(id))
                    for (const auto& st : mod->stats()) out.emplace_back(mod->hname(), st.name, st.last, st.samples);
        return std::pair{out, inst->network->sim().events_executed()};
    };
    const auto base = run(1, 1);
    // Both dist_source modules really drew: 200 outcomes each, besides the sinks' statistics.
    std::size_t drawn = 0;
    for (const auto& [mod, name, last, samples] : base.first)
        if (name.starts_with("Distribution.Distribution Outcomes")) drawn += samples.size();
    CHECK(drawn == 400);
    std::size_t compared = 0;
    for (const std::uint32_t p : {1u, 2u, 4u})
        for (const std::uint32_t t : {1u, 2u, 4u}) {
            INFO("partitions " << p << ", threads " << t);
            const auto r = run(p, t);
            CHECK(r.first == base.first);
            CHECK(r.second == base.second);
            ++compared;
        }
    CHECK(compared == 9);
}

TEST_CASE("when confinement leaves one partition of several asked for, the note names the model and nodes",
          "[registry][graph][confinement]") {
    // dA, s, d, dB with the stream s-d at zero delay: streams alone give two groups, {dA} {s d} {dB}
    // being three, and confinement joins dA with dB, so two.
    model::Model m = two_nodes(SimTime{});
    m.node_models.push_back(dist_node("dist_a", 1.0));
    m.nodes.insert(m.nodes.begin(), model::Node{"dA", "", "dist_a", 0, 0, {}});
    m.nodes.push_back(model::Node{"dB", "", "dist_a", 0, 0, {}});
    auto inst = instantiate(m, "", InstantiateOptions{.seed = 3, .partitions = 4});
    REQUIRE(inst.has_value());
    CHECK(inst->partitions == 2);
    CHECK(inst->confinement_note ==
          "--partitions 4 gives 2 partitions (3 without confinement): dist_source keeps network-wide state in "
          "file-scope variables, so dA and dB share one partition");
    // Asked for one, nothing to say; and where confinement costs nothing, nothing either.
    auto one = instantiate(m, "", InstantiateOptions{.seed = 3, .partitions = 1});
    REQUIRE(one.has_value());
    CHECK(one->confinement_note.empty());
    const model::Model mix = confined_mix();
    auto two = instantiate(mix, "", InstantiateOptions{.seed = 3, .partitions = 2});
    REQUIRE(two.has_value());
    CHECK(two->confinement_note.empty());
    // Six nodes, five groups: at --partitions 6 confinement costs one, and says so.
    auto six = instantiate(mix, "", InstantiateOptions{.seed = 3, .partitions = 6});
    REQUIRE(six.has_value());
    CHECK(six->confinement_note ==
          "--partitions 6 gives 5 partitions (6 without confinement): dist_source keeps network-wide state in "
          "file-scope variables, so dA and dB share one partition");
}

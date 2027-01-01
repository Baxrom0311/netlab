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

// Demand objects (sim/docs/process.md 8.1d): a traffic demand between two nodes, what op_topo_object
// and op_topo_assoc answer for it and for its nodes, and its attributes. Every association asserted
// here names the reference call site it was read from, in the numbering of the extraction at
// ~/opnet_std/std-full-2026-12-24/. PROVENANCE: ours (2026-12-28).
#include <catch2/catch_test_macros.hpp>

#include <cstdint>
#include <string>
#include <utility>
#include <vector>

#include "testnet.hpp"

using namespace netlab;
using namespace netlab::process;
using namespace netlab::process::kp;
using namespace netlab::process::testing;

namespace {

using V = std::vector<ObjId>;

DemandAttrs tech(std::string t) {
    DemandAttrs a;
    a.technology = std::move(t);
    return a;
}

}  // namespace

TEST_CASE("a demand is an object under the top level, of its kind, in creation order", "[demand]") {
    Network net({.seed = 1});
    const ObjId a = *net.add_node("a");
    const ObjId b = *net.add_node("b");
    const ObjId c = *net.add_node("c");

    auto d1 = net.add_demand("spvc_1", ObjType::DemandConn, a, c, tech("ATM SPVx"));
    REQUIRE(d1.has_value());
    const ObjId f1 = *net.add_demand("flow_1", ObjType::DemandFlow, b, a);
    const ObjId d2 = *net.add_demand("spvc_2", ObjType::DemandConn, b, c, tech("ATM PVx"));

    CHECK(net.object(*d1).type == ObjType::DemandConn);
    CHECK(net.object(f1).type == ObjType::DemandFlow);
    CHECK(net.object(*d1).parent == 0);  // under the top-level object, as a link is
    CHECK(net.object(*d1).name == "spvc_1");
    // atm/atm_spvx_conf.pr.c:5618 and atm/ams_atm_global_support.ex.c:382 walk them by index.
    CHECK(net.objects_of(ObjType::DemandConn) == V{*d1, d2});
    CHECK(net.objects_of(ObjType::DemandFlow) == V{f1});
    CHECK(net.objects_of(ObjType::MetaDemand) == V{*d1, f1, d2});
    REQUIRE(net.demand(*d1) != nullptr);
    CHECK(net.demand(*d1)->src == a);
    CHECK(net.demand(*d1)->dst == c);
    CHECK(net.demand(a) == nullptr);
    // `technology` (atm/atm_spvx_conf.pr.c:5619-5626 reads it to tell an SPVx from a PVx); not
    // stated, no attribute.
    CHECK(attr_as_string(*net.attr(*d1, "technology")) == "ATM SPVx");
    CHECK(attr_as_string(*net.attr(d2, "technology")) == "ATM PVx");
    CHECK_FALSE(net.attr_exists(f1, "technology"));
    CHECK(attr_as_string(*net.attr(*d1, "name")) == "spvc_1");
}

TEST_CASE("a demand and its nodes answer op_topo_assoc as the reference's sources read them", "[demand]") {
    Network net({.seed = 1});
    const ObjId a = *net.add_node("a");
    const ObjId b = *net.add_node("b");
    const ObjId c = *net.add_node("c");
    const ObjId ac = *net.add_demand("ac", ObjType::DemandConn, a, c);
    const ObjId ba = *net.add_demand("ba", ObjType::DemandFlow, b, a);
    const ObjId ab = *net.add_demand("ab", ObjType::DemandConn, a, b);

    // The demand: OUT is its source node, IN its destination -- atm/atm_spvx_conf.pr.c:4061 and
    // :4070, ip/ip_support.ex.c:1542-1543, applications/app_demand.pr.c:222-223.
    CHECK(net.associations(ac, TopoAssoc::Out, ObjType::Node) == V{a});
    CHECK(net.associations(ac, TopoAssoc::In, ObjType::Node) == V{c});
    CHECK(net.associations(ac, TopoAssoc::Out, ObjType::MetaNode) == V{a});
    CHECK(net.associations(ba, TopoAssoc::In, ObjType::Node) == V{a});
    CHECK(net.associations(ac, TopoAssoc::Out, ObjType::DemandConn).empty());
    // THROUGH: no source asks it; both ends, source first.
    CHECK(net.associations(ac, TopoAssoc::Through, ObjType::Node) == V{a, c});

    // A node: OUT the demands it is the source of, IN those it is the destination of, each kind
    // apart -- applications/app_demand.pr.c:114-120 (OUT DEMAND_FLOW) and :169-174 (IN), and
    // atm/ams_atm_call_control.pr.c:376-379, which counts all four.
    CHECK(net.associations(a, TopoAssoc::Out, ObjType::DemandConn) == V{ac, ab});
    CHECK(net.associations(a, TopoAssoc::In, ObjType::DemandConn).empty());
    CHECK(net.associations(a, TopoAssoc::In, ObjType::DemandFlow) == V{ba});
    CHECK(net.associations(a, TopoAssoc::Out, ObjType::DemandFlow).empty());
    CHECK(net.associations(b, TopoAssoc::Out, ObjType::DemandFlow) == V{ba});
    CHECK(net.associations(b, TopoAssoc::In, ObjType::DemandConn) == V{ab});
    CHECK(net.associations(c, TopoAssoc::In, ObjType::DemandConn) == V{ac});
    CHECK(net.associations(a, TopoAssoc::Out, ObjType::MetaDemand) == V{ac, ab});
    CHECK(net.associations(a, TopoAssoc::Through, ObjType::MetaDemand) == V{ac, ba, ab});
    // A demand is not a link: a node's links stay its links.
    CHECK(net.associations(a, TopoAssoc::Out, ObjType::MetaLink).empty());
    // Nor does it connect anything else: the nodes' modules and the top level see none.
    CHECK(net.associations(0, TopoAssoc::Through, ObjType::MetaDemand).empty());
}

TEST_CASE("what add_demand refuses, and that a refusal leaves nothing behind", "[demand]") {
    Network net({.seed = 1});
    add_scripted(net, "m");
    const ObjId a = *net.add_node("a");
    const ObjId b = *net.add_node("b");
    ModuleAttrs ma;
    ma.process_model = "m";
    const ObjId mod = *net.add_module(a, "p", ModuleKind::Processor, ma);
    REQUIRE(net.add_demand("d", ObjType::DemandConn, a, b).has_value());
    const std::size_t before = net.object_count();

    CHECK(net.add_demand("x", ObjType::Node, a, b).error() == KpError::InvalidArgument);
    CHECK(net.add_demand("x", ObjType::MetaDemand, a, b).error() == KpError::InvalidArgument);
    CHECK(net.add_demand("x", ObjType::DemandConn, a, a).error() == KpError::InvalidArgument);
    CHECK(net.add_demand("", ObjType::DemandConn, a, b).error() == KpError::InvalidArgument);
    CHECK(net.add_demand("x", ObjType::DemandConn, mod, b).error() == KpError::InvalidObject);
    CHECK(net.add_demand("x", ObjType::DemandConn, a, 9999).error() == KpError::InvalidObject);
    CHECK(net.add_demand("d", ObjType::DemandConn, b, a).error() == KpError::Duplicate);
    CHECK(net.object_count() == before);
    CHECK(net.objects_of(ObjType::MetaDemand).size() == 1);
    // The same name in the other kind is another object.
    CHECK(net.add_demand("d", ObjType::DemandFlow, b, a).has_value());

    // Nothing is added once the run has started.
    REQUIRE(net.run_until(sec(0.1)).has_value());
    CHECK(net.add_demand("late", ObjType::DemandConn, a, b).error() == KpError::Running);
}

TEST_CASE("a demand's attributes, compounds included, read through the KP as a model reads them", "[demand]") {
    Network net({.seed = 1});
    auto h = add_scripted(net, "m");
    const ObjId a = *net.add_node("a");
    const ObjId b = *net.add_node("b");
    ModuleAttrs ma;
    ma.process_model = "m";
    (void)*net.add_module(a, "p", ModuleKind::Processor, ma);
    DemandAttrs da = tech("ATM SPVx");
    da.attrs = {{"SPVX Type", AttrValue{std::int64_t{0}}}, {"Start Time", AttrValue{4.0}}};
    const ObjId d = *net.add_demand("spvc", ObjType::DemandConn, a, b, da);
    // A compound on a demand, as `Ingress Parameters` is (atm/atm_spvx_conf.pr.c:4114-4120).
    const ObjId comp = *net.add_compound(d, "Ingress Parameters");
    const ObjId row = *net.add_row(comp);
    net.set_attr(row, "Port", AttrValue{std::string("P1")});

    struct Read {
        int count = -1, flows = -1;
        ObjId found = kInvalidObjId, src = kInvalidObjId, dst = kInvalidObjId, row = kInvalidObjId;
        std::string technology, port;
        double start = -1;
        std::int64_t type = -1;
    } r;
    h->on_init = [&](Process&) {
        r.count = *op_topo_object_count(OPC_OBJTYPE_DEMAND_CONN);
        r.flows = *op_topo_object_count(OPC_OBJTYPE_DEMAND_FLOW);
        r.found = *op_topo_object(OPC_OBJTYPE_DEMAND_CONN, 0);
        r.src = *op_topo_assoc(r.found, OPC_TOPO_ASSOC_OUT, OPC_OBJTYPE_NDFIX, 0);
        r.dst = *op_topo_assoc(r.found, OPC_TOPO_ASSOC_IN, OPC_OBJTYPE_NDFIX, 0);
        r.technology = *op_ima_obj_attr_get_str(r.found, "technology");
        r.start = *op_ima_obj_attr_get_dbl(r.found, "Start Time");
        r.type = static_cast<std::int64_t>(*op_ima_obj_attr_get_dbl(r.found, "SPVX Type"));
        const ObjId c = *op_ima_obj_attr_get_objid(r.found, "Ingress Parameters");
        r.row = *op_topo_child(c, OPC_OBJTYPE_GENERIC, 0);
        r.port = *op_ima_obj_attr_get_str(r.row, "Port");
    };
    REQUIRE(net.run_until(sec(0.1)).has_value());
    CHECK(net.errors().empty());
    CHECK(r.count == 1);
    CHECK(r.flows == 0);
    CHECK(r.found == d);
    CHECK(r.src == a);
    CHECK(r.dst == b);
    CHECK(r.technology == "ATM SPVx");
    CHECK(r.start == 4.0);
    CHECK(r.type == 0);
    CHECK(r.row == row);
    CHECK(r.port == "P1");
}

namespace {

struct DemandWalk {
    std::vector<std::vector<std::int64_t>> walks;  // per node, in node order
    std::vector<Event> log;
    std::size_t errors = 0;
};

// Eight nodes, node i in partition i % parts, each with one processor; demands of both kinds run
// between nodes of different partitions. Every processor walks, from its own invocation, the
// demands of its node -- out and in, each kind -- to the far node and the demands' attributes, and
// then schedules itself at a time the walk decides, so a difference in what it found moves the
// event log.
DemandWalk run_demand_walk(std::uint32_t parts, std::uint32_t threads) {
    DemandWalk r;
    Network net({.seed = 11, .partitions = parts, .threads = threads});
    auto h = add_scripted(net, "m", &r.log);
    constexpr int kNodes = 8;
    std::vector<ObjId> nodes, mods;
    ModuleAttrs ma;
    ma.process_model = "m";
    for (int i = 0; i < kNodes; ++i) {
        nodes.push_back(*net.add_node("n" + std::to_string(i), static_cast<kernel::PartitionId>(static_cast<std::uint32_t>(i) % parts)));
        mods.push_back(*net.add_module(nodes.back(), "p", ModuleKind::Processor, ma));
    }
    for (int i = 0; i < kNodes; ++i) {
        for (int k : {1, 3}) {
            const int j = (i + k) % kNodes;
            DemandAttrs da = tech(k == 1 ? "ATM SPVx" : "ATM PVx");
            da.attrs = {{"Start Time", AttrValue{0.01 * (i + 1) + 0.001 * k}}};
            (void)*net.add_demand("c" + std::to_string(i) + "_" + std::to_string(j), ObjType::DemandConn,
                                  nodes[static_cast<std::size_t>(i)], nodes[static_cast<std::size_t>(j)], da);
        }
        const int j = (i + 2) % kNodes;
        (void)*net.add_demand("f" + std::to_string(i) + "_" + std::to_string(j), ObjType::DemandFlow,
                              nodes[static_cast<std::size_t>(i)], nodes[static_cast<std::size_t>(j)]);
    }
    r.walks.resize(kNodes);
    h->on_init = [&](Process& p) {
        const ObjId node = *op_topo_parent(p.module().objid());
        std::size_t k = 0;
        while (nodes[k] != node) ++k;
        std::vector<std::int64_t>& w = r.walks[k];
        w.push_back(*op_topo_object_count(OPC_OBJTYPE_DEMAND_CONN));
        w.push_back(*op_topo_object_count(OPC_OBJTYPE_DEMAND_FLOW));
        double latest = 0;
        for (TopoAssoc dir : {OPC_TOPO_ASSOC_OUT, OPC_TOPO_ASSOC_IN}) {
            for (ObjType kind : {OPC_OBJTYPE_DEMAND_CONN, OPC_OBJTYPE_DEMAND_FLOW}) {
                const int n = *op_topo_assoc_count(node, dir, kind);
                w.push_back(n);
                for (int i = 0; i < n; ++i) {
                    const ObjId d = *op_topo_assoc(node, dir, kind, i);
                    const TopoAssoc far = dir == OPC_TOPO_ASSOC_OUT ? OPC_TOPO_ASSOC_IN : OPC_TOPO_ASSOC_OUT;
                    w.push_back(static_cast<std::int64_t>(d));
                    w.push_back(static_cast<std::int64_t>(*op_topo_assoc(d, far, OPC_OBJTYPE_NDFIX, 0)));
                    if (kind == OPC_OBJTYPE_DEMAND_CONN && dir == OPC_TOPO_ASSOC_OUT) {
                        w.push_back(*op_ima_obj_attr_get_str(d, "technology") == "ATM SPVx" ? 1 : 2);
                        latest = std::max(latest, *op_ima_obj_attr_get_dbl(d, "Start Time"));
                    }
                }
            }
        }
        (void)op_intrpt_schedule_self(latest, static_cast<int>(w.size()));
    };
    (void)net.run_until(sec(1));
    r.errors = net.errors().size();
    canonicalise(r.log);
    return r;
}

}  // namespace

TEST_CASE("demand walks from every node, across partitions and threads", "[demand][determinism]") {
    const DemandWalk base = run_demand_walk(1, 1);
    REQUIRE(base.errors == 0);
    REQUIRE(base.walks.size() == 8);
    for (const auto& w : base.walks) {
        REQUIRE(w.size() >= 6);
        CHECK(w[0] == 16);  // two connection demands from each of eight nodes
        CHECK(w[1] == 8);
    }
    std::size_t selfs = 0;
    for (const Event& e : base.log)
        if (e.type == IntrptType::Self) ++selfs;
    CHECK(selfs == 8);
    for (auto [parts, threads] : {std::pair{1u, 2u}, std::pair{2u, 4u}, std::pair{4u, 8u}}) {
        const DemandWalk r = run_demand_walk(parts, threads);
        INFO("partitions " << parts << " threads " << threads);
        CHECK(r.errors == base.errors);
        CHECK(r.walks == base.walks);
        REQUIRE(r.log.size() == base.log.size());
        bool same = true;
        for (std::size_t i = 0; i < r.log.size(); ++i)
            same = same && r.log[i].module == base.log[i].module && r.log[i].type == base.log[i].type &&
                   r.log[i].time == base.log[i].time && r.log[i].code == base.log[i].code;
        CHECK(same);
    }
}

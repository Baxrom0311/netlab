// Finding K173: oms_pr_process_discover with a neighbour module keeps only the records whose module
// is connected to it. PROVENANCE: ours. What is asserted is utilities/oms/oms_pr.ex.c:473-497
// (oms_pr_rec_verify): after every attribute has matched, a record verifies only if
// `op_topo_connect_count` finds a connection between the neighbour module and the record's module
// in one direction or the other; with OPC_OBJID_INVALID there is no such test.
//
// The module tested is the one the record's "module objid" names, as the reference reads it; a
// record with no such attribute -- a native record of this product may have none -- is tested by
// the module the registry keeps for it (an adaptation; the reference would read a missing
// attribute). The proxy and bare peers below pin both halves.
//
// The searches this decides in the reference's own models: ams_ipif_v4.pr.c:4201-4207 (its call
// control), eth_mac_v2.pr.c:931-934 (its ARP), wlan_mac.pr.c:7416-7419 (its ARP) -- each passes
// its own module as the neighbour and ends the run on more than one.
#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "netlab/process/kp.hpp"
#include "netlab/process/module.hpp"

extern "C" {
#include "opnet.h"
#include "oms_pr.h"
}

using namespace netlab;
using namespace netlab::process;

namespace {

struct Found {
    std::vector<Objid> with_neighbour;     // discovered with the searcher as the neighbour
    std::vector<Objid> without_neighbour;  // and with OPC_OBJID_INVALID, scoped by node objid
};
Found* g_found = nullptr;
// Who registers what: by module object id, the peers that publish no "module objid" at all (as a
// native record of this product may not) and the one that publishes ANOTHER module's.
Objid g_bare = OPC_OBJID_INVALID;
Objid g_proxy = OPC_OBJID_INVALID;
Objid g_proxy_names = OPC_OBJID_INVALID;

std::vector<Objid> drain(List& l) {
    std::vector<Objid> out;
    while (::op_prg_list_size(&l) > 0) {
        auto h = static_cast<OmsT_Pr_Handle>(::op_prg_list_remove(&l, OPC_LISTPOS_HEAD));
        // The process's own module (a record of the bare peer has no "module objid" to read).
        Objid m = OPC_OBJID_INVALID;
        if (::oms_pr_attr_get(h, "module objid", OMSC_PR_OBJID, &m) != OPC_COMPCODE_SUCCESS) m = g_bare;
        out.push_back(m);
    }
    return out;
}

// Registers "protocol" = "k173_peer" with its module objid at begin-simulation, as the reference's
// models register (ip/ip_arp_v4.pr.c:2842-2850).
class Peer final : public Process {
public:
    const FsmDef& fsm() const override {
        static const FsmDef def = [] {
            FsmDef d;
            d.model = "test_k173_peer";
            d.initial = "reg";
            d.states = {{"reg", true, "reg", "", "register"}, {"idle", false, "", "", "idle"}};
            d.transitions = {{"reg", "idle", "default", "", "tr_0"}, {"idle", "idle", "", "", "tr_1"}};
            d.intrpts.begsim = true;
            return d;
        }();
        return def;
    }
    void bind(Binder& b) override { b.exec("reg", &Peer::reg); }

private:
    void reg() {
        const Objid self = ::op_id_self();
        OmsT_Pr_Handle h = ::oms_pr_process_register(::op_topo_parent(self), self, ::op_pro_self(), "k173_peer");
        REQUIRE(h != nullptr);
        if (self == g_bare) {
            REQUIRE(::oms_pr_attr_set(h, "protocol", OMSC_PR_STRING, "k173_peer", OPC_NIL) == OPC_COMPCODE_SUCCESS);
            return;
        }
        const Objid named = self == g_proxy ? g_proxy_names : self;
        REQUIRE(::oms_pr_attr_set(h, "protocol", OMSC_PR_STRING, "k173_peer", "module objid", OMSC_PR_OBJID, named,
                                  OPC_NIL) == OPC_COMPCODE_SUCCESS);
    }
};

// At 1 ms, after every peer has registered, discovers the peers of its node both ways.
class Searcher final : public Process {
public:
    const FsmDef& fsm() const override {
        static const FsmDef def = [] {
            FsmDef d;
            d.model = "test_k173_searcher";
            d.initial = "init";
            d.states = {{"init", true, "init", "", "init"}, {"wait", false, "", "search", "search"}};
            d.transitions = {{"init", "wait", "default", "", "tr_0"}, {"wait", "wait", "", "", "tr_1"}};
            d.intrpts.begsim = true;
            return d;
        }();
        return def;
    }
    void bind(Binder& b) override {
        b.exec("init", &Searcher::init);
        b.exec("search", &Searcher::search);
    }

private:
    void init() { (void)::op_intrpt_schedule_self(0.001, 0); }
    void search() {
        if (::op_intrpt_type() != OPC_INTRPT_SELF) return;
        const Objid self = ::op_id_self();
        const Objid node = ::op_topo_parent(self);
        List l;
        ::op_prg_list_init(&l);
        (void)::oms_pr_process_discover(self, &l, "node objid", OMSC_PR_OBJID, node, "protocol", OMSC_PR_STRING,
                                        "k173_peer", OPC_NIL);
        g_found->with_neighbour = drain(l);
        ::op_prg_list_init(&l);
        (void)::oms_pr_process_discover(OPC_OBJID_INVALID, &l, "node objid", OMSC_PR_OBJID, node, "protocol",
                                        OMSC_PR_STRING, "k173_peer", OPC_NIL);
        g_found->without_neighbour = drain(l);
    }
};

}  // namespace

TEST_CASE("K173 a discovery from a module keeps only the peers connected to it, either way",
          "[refport][pr][K173]") {
    Found f;
    g_found = &f;
    Network net({.seed = 1});
    REQUIRE(net.models().add("test_k173_peer", [] { return std::unique_ptr<Process>(std::make_unique<Peer>()); }).has_value());
    REQUIRE(net.models()
                .add("test_k173_searcher", [] { return std::unique_ptr<Process>(std::make_unique<Searcher>()); })
                .has_value());
    const ObjId node = *net.add_node("n");
    const auto add = [&](const char* name, const char* model) {
        ModuleAttrs a;
        a.process_model = model;
        return *net.add_module(node, name, ModuleKind::Processor, a);
    };
    const ObjId searcher = add("searcher", "test_k173_searcher");
    const ObjId out = add("out", "test_k173_peer");    // a stream from the searcher to it
    const ObjId in = add("in", "test_k173_peer");      // a stream from it to the searcher
    const ObjId wire = add("wire", "test_k173_peer");  // a statistic wire from it to the searcher
    const ObjId far = add("far", "test_k173_peer");    // not connected to the searcher
    const ObjId far2 = add("far2", "test_k173_peer");  // connected only to `far`
    const ObjId bare = add("bare", "test_k173_peer");  // in-stream to the searcher, no "module objid"
    const ObjId proxy = add("proxy", "test_k173_peer");  // not connected, but its record names `out`
    g_bare = static_cast<Objid>(bare);
    g_proxy = static_cast<Objid>(proxy);
    g_proxy_names = static_cast<Objid>(out);
    REQUIRE(net.add_stream(searcher, out, StreamAttrs{0, 0, SimTime{}, IntrptMethod::Scheduled}).has_value());
    REQUIRE(net.add_stream(in, searcher, StreamAttrs{0, 0, SimTime{}, IntrptMethod::Scheduled}).has_value());
    REQUIRE(net.add_statwire(wire, searcher, StatwireAttrs{"x", 0, SimTime{}, IntrptMethod::Scheduled, {}}).has_value());
    REQUIRE(net.add_stream(far, far2, StreamAttrs{0, 0, SimTime{}, IntrptMethod::Scheduled}).has_value());
    REQUIRE(net.add_stream(bare, searcher, StreamAttrs{0, 1, SimTime{}, IntrptMethod::Scheduled}).has_value());
    REQUIRE(net.run_until(SimTime::from_seconds(0.01), false));
    g_found = nullptr;
    g_bare = g_proxy = g_proxy_names = OPC_OBJID_INVALID;
    CHECK(net.errors().empty());
    const auto has = [](const std::vector<Objid>& v, ObjId m) {
        return std::find(v.begin(), v.end(), static_cast<Objid>(m)) != v.end();
    };
    CHECK(f.without_neighbour.size() == 7);  // no neighbour: every peer of the node
    // The neighbour test, on the module each record NAMES, as oms_pr_rec_verify reads it: the
    // three connected peers, the proxy (unconnected itself, but its record names `out`), and the
    // bare peer, whose record names no module, by the registry's module that stands in for it.
    REQUIRE(f.with_neighbour.size() == 5);
    CHECK(std::count(f.with_neighbour.begin(), f.with_neighbour.end(), static_cast<Objid>(out)) == 2);
    CHECK(has(f.with_neighbour, in));
    CHECK(has(f.with_neighbour, wire));
    CHECK(has(f.with_neighbour, bare));
    CHECK_FALSE(has(f.with_neighbour, far));
    CHECK_FALSE(has(f.with_neighbour, far2));
}

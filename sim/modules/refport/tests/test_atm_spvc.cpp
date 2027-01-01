// The ATM SPVC configuration: the reference's ATM_SPVx_Config node (oms_atm_spvx_conf and its
// parser atm_spvx_conf) and the background-traffic pair call control spawns for a node with a
// demand (ams_basetraf, oms_basetraf_src), each compiled verbatim in ref/src.
//
// PROVENANCE: ours. The devices are the device library's documents (model/library/devices/atm.json,
// imported from the reference's node models). What each case expects is read off the reference's
// code and cited by file and line; line numbers are our copies' in ref/src.
//
// The demands' attributes are SET here, every one the parser reads (atm_spvx_conf.pr.c:4058-4335):
// the demand model's own defaults (demands/atm_spvx.demand.m) are not read by this product yet, so
// each value below is this test's input and not a claim about that file.
#include <catch2/catch_test_macros.hpp>

#include <cstdint>
#include <fstream>
#include <iterator>
#include <string>
#include <variant>
#include <vector>

#include "json_codec.hpp"
#include "netlab/ethernet/builder.hpp"
#include "netlab/model/device_instance.hpp"
#include "netlab/model/model.hpp"
#include "netlab/process/module.hpp"
#include "netlab/refport/ref_process.hpp"

extern "C" {
// ams_support_v2.ex.c:28: the network's list of permanent virtual circuits, which atm_spvx_conf
// fills in SPVX_Conf (atm_spvx_conf.pr.c:6125-6126, :4420) and empties in list_cleanup.
struct PrgT_List;
extern PrgT_List* pvx_list_ptr;
int op_prg_list_size(const PrgT_List* list_ptr);
}

namespace {

namespace process = netlab::process;
namespace refport = netlab::refport;
using process::AttrValue;
using process::ObjId;
using process::ObjType;

netlab::model::Model atm_family() {
    std::ifstream f(std::string(NLM_DEVICE_LIB_DIR) + "/atm.json", std::ios::binary);
    const std::string text{std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>()};
    auto m = netlab::model::json::from_json(text);
    REQUIRE(m.has_value());
    return std::move(*m);
}

const netlab::model::NodeModel& device(const netlab::model::Model& fam, const char* name) {
    for (const auto& nm : fam.node_models)
        if (nm.name == name) return nm;
    FAIL("no node model " << name << " in atm.json");
    return fam.node_models.front();
}

// The first row of compound `comp` on `obj`.
ObjId first_row(process::Network& net, ObjId obj, const char* comp) {
    const auto c = net.attr(obj, comp);
    REQUIRE(c.has_value());
    REQUIRE(std::holds_alternative<ObjId>(*c));
    const auto& rows = net.object(std::get<ObjId>(*c)).children;
    REQUIRE_FALSE(rows.empty());
    return rows.front();
}

// A new compound attribute `comp` on `owner` with one empty row.
ObjId new_row(process::Network& net, ObjId owner, const char* comp) {
    auto c = net.add_compound(owner, comp);
    REQUIRE(c.has_value());
    auto r = net.add_row(*c);
    REQUIRE(r.has_value());
    return *r;
}

// One SPVC demand from `src` to `dst`, with every attribute oms_atm_one_spvx_attr_parse reads.
ObjId add_spvc(process::Network& net, const char* name, ObjId src, ObjId dst, const char* category,
               double start_time) {
    process::DemandAttrs a;
    a.technology = "ATM SPVx";  // the parser takes a demand whose technology is this (:5628)
    a.attrs = {
        {"Connection Description", AttrValue{std::string("Not Used")}},  // AMSC_SPVX_CONFIG_NOT_USED_STR
        {"SPVX Type", AttrValue{std::int64_t{0}}},                       // 0 is a PVC (ams_atm_call_control.pr.c:837)
        {"AAL Type", AttrValue{std::int64_t{5}}},
        {"Start Time", AttrValue{start_time}},
        {"Deletion Time", AttrValue{-1.0}},  // not after the start: the end of the simulation (:4151-4162)
        {"Connection Weight", AttrValue{std::int64_t{1}}},
    };
    auto d = net.add_demand(name, ObjType::DemandConn, src, dst, std::move(a));
    REQUIRE(d.has_value());
    // Source and destination ports "Unassigned": both ends are stumps (:4372-4373), so nothing is
    // stitched, and the switch's call control picks the port.
    for (const char* end : {"Source Node Configuration", "Destination Node Configuration"}) {
        const ObjId row = new_row(net, *d, end);
        net.set_attr(row, "Port", AttrValue{std::string("Unassigned")});
        net.set_attr(row, "VPI", AttrValue{std::int64_t{-1}});
        net.set_attr(row, "VCI", AttrValue{std::int64_t{-1}});
    }
    // The traffic contract: the generator's own default row (ams_traf_gen_v3.pr.m), its category
    // set, with the characteristic names the parser reads when a config node exists (:4189-4199).
    auto tc = net.add_compound(*d, "Traffic Contract");
    REQUIRE(tc.has_value());
    auto row = refport::add_default_row(net, *tc, "ams_traf_gen_v3", "Traffic Contract");
    REQUIRE(row.has_value());
    net.set_attr(*row, "Category", AttrValue{std::string(category)});
    const ObjId chars = new_row(net, *row, "Traffic Characteristics");
    net.set_attr(chars, "Incoming", AttrValue{std::string("Default")});
    net.set_attr(chars, "Outgoing", AttrValue{std::string("Default")});
    // No preferred route: one row whose Path Configuration has none (:4249-4256).
    const ObjId pref = new_row(net, *d, "Preferred Routes");
    REQUIRE(net.add_compound(pref, "Path Configuration").has_value());
    return *d;
}

enum class Config { None, First, Last };

struct SpvcNet {
    ObjId sw[3]{};
    ObjId cc[3]{};  // each switch's ATM_call_control
    ObjId cfg_module = process::kInvalidObjId;
};

// Three atm4_crossconn_adv in a line, sw0 - sw1 - sw2, on OC-1 trunks of 1 us (as the ATM priority
// case's trunk), each with its node model's four port rows (finding K125); an ATM_SPVx_Config
// created before or after them, or none; two SPVCs sw0 -> sw2 starting at `start`.
SpvcNet build(process::Network& net, Config config, int mode, double start = 1.0) {
    REQUIRE(refport::register_ref_models(net.models()).has_value());
    REQUIRE(refport::register_atm_formats(net.formats()).has_value());
    netlab::ethernet::register_models(net);
    const auto fam = atm_family();
    SpvcNet n;
    auto config_node = [&] {
        auto c = netlab::model::instantiate_device(net, device(fam, "ATM_SPVx_Config"), "spvx_config");
        REQUIRE(c.has_value());
        n.cfg_module = c->module("SPVx_CONFIG");
        // The node's compound attributes, declared as the start of the run would, so that the
        // sequencing mode can be set (atm_spvx_conf.pr.c:5925-5931 reads it).
        const auto* decl = net.models().declarer("oms_atm_spvx_conf");
        REQUIRE(decl != nullptr);
        REQUIRE((*decl)(net, n.cfg_module).has_value());
        const ObjId seq = first_row(net, n.cfg_module, "SPVX Demand Sequencing");
        net.set_attr(seq, "Mode", AttrValue{std::int64_t{mode}});
    };
    if (config == Config::First) config_node();
    std::vector<netlab::model::DeviceInstance> sw;
    for (int i = 0; i < 3; ++i) {
        auto s = netlab::model::instantiate_device(net, device(fam, "atm4_crossconn_adv"), "sw" + std::to_string(i));
        REQUIRE(s.has_value());
        n.sw[i] = s->node;
        n.cc[i] = s->module("ATM_call_control");
        REQUIRE(refport::add_atm_switch_port_rows(net, s->module("ATM_layer"), 4).has_value());
        sw.push_back(std::move(*s));
    }
    process::LinkAttrs trunk;
    trunk.data_rate = 77.76e6;
    trunk.delay = netlab::SimTime::from_us(1);
    for (std::size_t i = 0; i < 2; ++i)
        REQUIRE(net.add_link("trunk" + std::to_string(i),
                             process::LinkEnds{sw[i].module("pt_1"), sw[i].module("pr_1"), sw[i + 1].module("pt_0"),
                                               sw[i + 1].module("pr_0")},
                             trunk)
                    .has_value());
    if (config == Config::Last) config_node();
    (void)add_spvc(net, "SPVC-A", n.sw[0], n.sw[2], "CBR", start);
    (void)add_spvc(net, "SPVC-B", n.sw[0], n.sw[2], "UBR", start);
    return n;
}

// What the switches' call control processes hold at 0.5 s, before any SPVC starts.
struct ReadOrder {
    int mode[3]{-9, -9, -9};  // call control's `spvx_setup_mode` (ams_atm_call_control.pr.c:2645)
    int pvx_list = -1;        // entries of the network's PVX list
    std::size_t cc_processes = 0;  // live processes in the three call-control modules together
    std::size_t cfg_processes = 0;
    int cfg_begsim_position = -1;  // the config module's place in the begsim order, -1 for none
    std::vector<std::string> errors;
    std::string end_message;
};

ReadOrder run_read_order(Config config, int mode, std::uint32_t threads = 1) {
    process::Network net({.seed = 1, .partitions = 1, .threads = threads});
    const SpvcNet n = build(net, config, mode);
    const auto order = net.begsim_order();
    ReadOrder r;
    for (std::size_t i = 0; i < order.size(); ++i)
        if (order[i]->objid() == n.cfg_module) r.cfg_begsim_position = static_cast<int>(i);
    // `final` false: the end-of-run termination blocks free the state blocks svar reads.
    (void)net.run_until(netlab::SimTime::from_seconds(0.5), false);
    for (int i = 0; i < 3; ++i) {
        process::ProcessorModule* m = net.module(n.cc[i]);
        REQUIRE(m != nullptr);
        auto* p = dynamic_cast<refport::RefProcess*>(m->process(m->root()));
        REQUIRE(p != nullptr);
        if (void* v = p->svar("spvx_setup_mode")) r.mode[i] = *static_cast<int*>(v);
        r.cc_processes += m->live_processes();
    }
    if (n.cfg_module != process::kInvalidObjId) r.cfg_processes = net.module(n.cfg_module)->live_processes();
    r.pvx_list = pvx_list_ptr ? op_prg_list_size(pvx_list_ptr) : -1;
    for (const auto& e : net.errors()) r.errors.push_back(e.message);
    if (net.sim_ended()) r.end_message = net.end_message();
    return r;
}

std::string joined(const std::vector<std::string>& v) {
    std::string s;
    for (const auto& x : v) s += x + "\n";
    return s;
}

}  // namespace

TEST_CASE("the four SPVC models register, and each keeps network-wide state", "[refport][atm][spvc]") {
    process::ProcessModelRegistry reg;
    REQUIRE(refport::register_ref_models(reg).has_value());
    for (const char* m : {"oms_atm_spvx_conf", "atm_spvx_conf", "ams_basetraf", "oms_basetraf_src"}) {
        INFO(m);
        CHECK(reg.find(m) != nullptr);
        // Each reaches network-wide objects (sim/tools/opnet/ref_state_audit.tsv), so each is
        // confined to one partition (finding K50).
        CHECK(reg.confined_to_one_partition(m));
    }
}

// Finding K166: the parser reads `SPVX Configuration File` and `PVX Configuration File` into
// 128-byte stack buffers (atm_spvx_conf.pr.c:944, :3250) and compares each with "NOT_USED". The
// config node's module declares both from its .pr.m, so on every path through the node the read
// writes the buffer.
TEST_CASE("the config node declares both configuration files as NOT_USED (finding K166)", "[refport][atm][spvc][K166]") {
    process::Network net({.seed = 1});
    REQUIRE(refport::register_ref_models(net.models()).has_value());
    const auto fam = atm_family();
    auto c = netlab::model::instantiate_device(net, device(fam, "ATM_SPVx_Config"), "spvx_config");
    REQUIRE(c.has_value());
    const ObjId m = c->module("SPVx_CONFIG");
    for (const char* a : {"SPVX Configuration File", "PVX Configuration File"}) {
        INFO(a);
        const auto v = net.attr(m, a);
        REQUIRE(v.has_value());
        REQUIRE(std::holds_alternative<std::string>(*v));
        CHECK(std::get<std::string>(*v) == "NOT_USED");
    }
}

// The sequential-mode read order (sim/docs/atm.md, "SPVCs"): atm_spvx_conf writes the mode in Init
// (atm_spvx_conf.pr.c:5925-5933) at the config node's begsim; each call control reads it once, in
// spawn_basetraf (ams_atm_call_control.pr.c:2645), after neighbour notification, which its begsim
// only starts. Every begsim runs before the first notification, so the read sees the write
// whatever the begsim order among nodes (finding K72).
TEST_CASE("call control reads the sequencing mode the config node set, config node last", "[refport][atm][spvc][spvc_order]") {
    const ReadOrder r = run_read_order(Config::Last, 1);
    INFO("errors: " << joined(r.errors) << "end: " << r.end_message);
    INFO("config module's begsim position " << r.cfg_begsim_position);
    CHECK(r.errors.empty());
    CHECK(r.end_message.empty());
    for (int i = 0; i < 3; ++i) CHECK(r.mode[i] == 1);
    CHECK(r.pvx_list == 2);
}

TEST_CASE("call control reads the sequencing mode the config node set, config node first", "[refport][atm][spvc][spvc_order]") {
    const ReadOrder r = run_read_order(Config::First, 1);
    INFO("errors: " << joined(r.errors) << "end: " << r.end_message);
    INFO("config module's begsim position " << r.cfg_begsim_position);
    CHECK(r.errors.empty());
    CHECK(r.end_message.empty());
    CHECK(r.cfg_begsim_position == 0);
    for (int i = 0; i < 3; ++i) CHECK(r.mode[i] == 1);
    CHECK(r.pvx_list == 2);
}

TEST_CASE("simultaneous mode reads 0 at every call control", "[refport][atm][spvc][spvc_order]") {
    const ReadOrder r = run_read_order(Config::Last, 0);
    INFO("errors: " << joined(r.errors) << "end: " << r.end_message);
    CHECK(r.errors.empty());
    CHECK(r.end_message.empty());
    for (int i = 0; i < 3; ++i) CHECK(r.mode[i] == 0);
    CHECK(r.pvx_list == 2);
}

// Without a config node, the first call control to reach spawn_basetraf creates atm_spvx_conf
// itself, with argument memory (ams_atm_call_control.pr.c:1413-1445), so the parser does not read
// a mode (atm_spvx_conf.pr.c:5913) and every call control reads the default, 0.
TEST_CASE("without a config node call control parses the demands and the mode stays 0", "[refport][atm][spvc][spvc_order]") {
    const ReadOrder with = run_read_order(Config::Last, 0);
    const ReadOrder r = run_read_order(Config::None, 0);
    INFO("errors: " << joined(r.errors) << "end: " << r.end_message);
    CHECK(r.errors.empty());
    CHECK(r.end_message.empty());
    for (int i = 0; i < 3; ++i) CHECK(r.mode[i] == 0);
    CHECK(r.pvx_list == 2);
    // The parser lives in a call-control module now: one process more there than with the node.
    CHECK(r.cc_processes == with.cc_processes + 1);
    CHECK(with.cfg_processes == 2);  // oms_atm_spvx_conf and its atm_spvx_conf
}

TEST_CASE("the SPVC read order does not depend on the thread count", "[refport][atm][spvc][spvc_order]") {
    const ReadOrder one = run_read_order(Config::Last, 1, 1);
    for (std::uint32_t t : {2u, 4u}) {
        INFO("threads " << t);
        const ReadOrder r = run_read_order(Config::Last, 1, t);
        for (int i = 0; i < 3; ++i) CHECK(r.mode[i] == one.mode[i]);
        CHECK(r.pvx_list == one.pvx_list);
        CHECK(r.cc_processes == one.cc_processes);
        CHECK(r.cfg_processes == one.cfg_processes);
        CHECK(r.errors == one.errors);
    }
}

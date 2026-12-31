// The five coax devices of the library -- `ethcoax_station_adv` and the four
// `ethcoax<N>_bridge_adv` -- built from their device documents, tapped onto bus segments built
// from a network document, and run.
//
// Until 2026-12-23 the five were model-complete (D1) and refused at D2: a bus transceiver is a tap
// on a medium the device document cannot carry (src/coverage.cpp, transceiver_model). The medium
// is the bus LINK's, so it comes from the network document: `instantiate_network` builds one
// `eth_bus_medium` and one LKBUS object per segment and taps each node's transceivers onto it
// (`attach_to_bus`), and the receivers' carrier and collision wires -- which the medium computes
// for every tap -- are made then. Each case asserts what a device DOES on a bus, citing the source
// line that says it must (D3); the determinism case runs the bridged network at several thread and
// partition counts.
//
// Our own code; the models it runs are the reference's (`eth_mac_v2`, ported from the C its op_mko
// generated) and ours (`eth_defer_v2`, `bridge_dispatch_v2`, `ethernet_mac_interface`,
// `bursty_source`, `eth_bus_*`), each named where it matters.
#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <format>
#include <fstream>
#include <memory>
#include <sstream>
#include <string>
#include <vector>

#include <catch2/catch_test_macros.hpp>

#include "json_codec.hpp"
#include "netlab/apps/config.hpp"
#include "netlab/ethernet/bridge.hpp"
#include "netlab/ethernet/shared.hpp"
#include "netlab/kernel/event.hpp"
#include "netlab/model/coverage.hpp"
#include "netlab/model/device_instance.hpp"
#include "netlab/model/model.hpp"
#include "netlab/process/module.hpp"
#include "netlab/registry/all_models.hpp"

namespace fs = std::filesystem;
using namespace netlab;
using model::NodeModel;
using process::ObjId;
using process::ObjType;

namespace {

std::string slurp(const fs::path& p) {
    std::ifstream in(p, std::ios::binary);
    REQUIRE(in.good());
    std::ostringstream ss;
    ss << in.rdbuf();
    return ss.str();
}

// The library, with the `.nd.m` presets applied: the bridges' port MACs are "Default (Switch)",
// promiscuous, and the station's MAC "Default (Host)" (library/devices/module_attr_presets.tsv).
const std::vector<model::Model>& library() {
    static const std::vector<model::Model> lib = [] {
        const fs::path dir(NLM_DEVICE_LIB_DIR);
        std::vector<fs::path> files;
        for (const auto& e : fs::directory_iterator(dir))
            if (e.is_regular_file() && e.path().extension() == ".json") files.push_back(e.path());
        std::sort(files.begin(), files.end());
        std::vector<model::Model> out;
        for (const auto& f : files) {
            auto m = model::json::from_json(slurp(f));
            REQUIRE(m.has_value());
            out.push_back(std::move(*m));
        }
        REQUIRE(model::apply_module_attr_presets(out, slurp(dir / "module_attr_presets.tsv")).has_value());
        return out;
    }();
    return lib;
}

std::vector<const NodeModel*> devices() {
    std::vector<const NodeModel*> v;
    for (const auto& m : library())
        for (const auto& nm : m.node_models) v.push_back(&nm);
    return v;
}

const NodeModel& device(std::string_view name) {
    for (const NodeModel* nm : devices())
        if (nm->name == name) return *nm;
    FAIL("no device " << name);
    throw;  // unreachable
}

constexpr const char* kCoax[] = {"ethcoax_station_adv", "ethcoax2_bridge_adv", "ethcoax4_bridge_adv",
                                 "ethcoax8_bridge_adv", "ethcoax16_bridge_adv"};

struct World {
    std::unique_ptr<process::Network> net;
    std::shared_ptr<apps::AppsEnv> env = std::make_shared<apps::AppsEnv>();
    std::unique_ptr<ethernet::EthShared> shared = std::make_unique<ethernet::EthShared>();
    model::NetworkInstance inst;

    explicit World(process::NetworkConfig cfg = {}) {
        net = std::make_unique<process::Network>(cfg);
        const auto r = registry::register_all_process_models(*net, env);
        REQUIRE(r.refusals.empty());
        ethernet::EthShared::install(*net, *shared);  // the bridge reads it at init
    }
    void build(const model::Model& doc) {
        const auto all = devices();
        auto r = model::instantiate_network(*net, doc, all);
        INFO((r ? std::string() : r.error().message));
        REQUIRE(r.has_value());
        inst = std::move(*r);
    }
    ObjId mod(std::string_view node, std::string_view module) const {
        const model::DeviceInstance* d = inst.device(node);
        REQUIRE(d != nullptr);
        const ObjId id = d->module(module);
        REQUIRE(id != process::kInvalidObjId);
        return id;
    }
    std::vector<process::Sample> stat(std::string_view node, std::string_view module, std::string_view name) const {
        const auto* s = net->local_stat(mod(node, module), name);
        return s ? std::vector<process::Sample>(s->begin(), s->end()) : std::vector<process::Sample>{};
    }
    // Samples of value `v`, which for the MAC's counting statistics is one per event.
    std::vector<SimTime> times(std::string_view node, std::string_view module, std::string_view name, double v) const {
        std::vector<SimTime> out;
        for (const auto& s : stat(node, module, name))
            if (s.value == v) out.push_back(s.time);
        return out;
    }
};

model::LinkModel coax_link() {
    model::LinkModel lm;
    lm.name = "10Base2";
    lm.kind = model::LinkKind::Bus;
    lm.rate_bps = 1e7;
    return lm;
}

model::NamedValue attr(std::string name, model::Value v) { return model::NamedValue{std::move(name), std::move(v)}; }

// A station with a static address that sends `size` bytes to `dest` every `every` seconds from
// `start` (bursty_source held ON for the whole run), or never when `start` is negative.
model::Node station(std::string name, std::int64_t address, std::int64_t dest, double start, double every = 0.01,
                    int size = 100) {
    model::Node n;
    n.name = std::move(name);
    n.node_model = "ethcoax_station_adv";
    n.attrs.push_back(attr("mac.MAC Parameters.Address", model::Value::integer(address)));
    n.attrs.push_back(attr("eth_mac_intf.low dest address", model::Value::integer(dest)));
    n.attrs.push_back(attr("eth_mac_intf.high dest address", model::Value::integer(dest)));
    n.attrs.push_back(attr("bursty_gen.Start Time",
                           model::Value::string(start < 0 ? "constant (1000000)" : std::format("constant ({})", start))));
    // bursty_source goes OFF first at its start time (apps/src/traf_gen.cpp, spec 15.2): an OFF
    // period of 0, then ON for the rest of the run.
    n.attrs.push_back(attr("bursty_gen.OFF State Time", model::Value::string("constant (0)")));
    n.attrs.push_back(attr("bursty_gen.ON State Time", model::Value::string("constant (1000000)")));
    n.attrs.push_back(attr("bursty_gen.Interarrival Time", model::Value::string(std::format("constant ({})", every))));
    n.attrs.push_back(attr("bursty_gen.Packet Size", model::Value::string(std::format("constant ({})", size))));
    return n;
}

model::Link tap(std::string name, std::string bus, std::string a, std::string b, std::string b_module = {}) {
    model::Link l;
    l.name = std::move(name);
    l.link_model = "10Base2";
    l.a = std::move(a);
    l.b = std::move(b);
    l.b_module = std::move(b_module);
    l.attrs.push_back(attr("bus", model::Value::string(std::move(bus))));
    return l;
}

// The reference's coax MAC initialises in zero-delay steps that need the reference's order of one
// instant: a bridge's port MAC must not leave its start state before every MAC of the node has
// resolved its address, and a library station's interface (created before its MAC) must find the
// MAC registered. Until finding K72 closed (2026-12-23) both were refused by name under the
// kernel's old order and these cases ran a second time under a switch; the kernel's order is the
// reference's now and they simply run.

}  // namespace

// ---- structure -------------------------------------------------------------------------------

TEST_CASE("each coax device is built with the reference's bus transceiver objects", "[devices][coax]") {
    for (const char* name : kCoax) {
        INFO(name);
        World w;
        const NodeModel& nm = device(name);
        auto inst = model::instantiate_device(*w.net, nm);
        INFO((inst ? std::string() : inst.error().message));
        REQUIRE(inst.has_value());
        std::size_t tx = 0, rx = 0;
        for (const auto& m : nm.modules) {
            if (model::medium_of(m) != model::Medium::Bus) continue;
            const ObjId id = inst->module(m.name);
            const bool is_tx = m.kind == model::ModuleKind::Transmitter;
            // BUTX / BURX with their one channel under `channel` (ref/src/eth_mac_v2.pr.c:768-784
            // walks the transmitter's that way for its data rate).
            REQUIRE(w.net->object(id).type == (is_tx ? ObjType::BusTx : ObjType::BusRx));
            CHECK(w.net->attr(id, "process model") ==
                  process::AttrValue{std::string(is_tx ? "eth_bus_tx" : "eth_bus_rx")});
            const auto comp = w.net->attr(id, "channel");
            REQUIRE(comp.has_value());
            const auto& ch = w.net->object(std::get<ObjId>(*comp)).children;
            REQUIRE(ch.size() == 1);
            CHECK(w.net->object(ch[0]).type == (is_tx ? ObjType::BusTxCh : ObjType::BusRxCh));
            // The document states 10 Mbit/s for every coax channel, as a one-element list.
            CHECK(w.net->attr(ch[0], "data rate") == process::AttrValue{1e7});
            CHECK_FALSE(w.net->tap_of(id).has_value());  // a device on its own is on no bus
            ++(is_tx ? tx : rx);
        }
        CHECK(tx == rx);
        CHECK(tx == (std::string_view(name) == "ethcoax_station_adv" ? 1u : std::stoul(std::string(name).substr(7))));
        // Each port: the transmitter the MAC feeds, and the receiver that feeds that MAC.
        REQUIRE(inst->bus_ports.size() == tx);
        for (const auto& [t, r] : inst->bus_ports) {
            INFO(t << " <-> " << r);
            CHECK_FALSE(r.empty());
            CHECK(t.substr(t.find("_tx")) == ("_tx" + r.substr(r.find("_rx") + 3)));
            // The coax MAC's own question (eth_mac_v2.pr.c:758): its out stream's bus transmitter.
            ObjId mac = process::kInvalidObjId;
            for (const auto& c : nm.connections)
                if (c.kind == model::ConnKind::Stream && c.dst_module == t) mac = inst->module(c.src_module);
            CHECK(w.net->associations(mac, process::TopoAssoc::Out, ObjType::BusTx) == std::vector<ObjId>{inst->module(t)});
        }
        // Two wires per receiver wait for the tap -- carrier to the deference process, collision
        // status to the MAC -- and none was built dead.
        CHECK(inst->bus_wires.size() == 2 * rx);
        for (const auto& pw : inst->bus_wires)
            CHECK((pw.stat == "bus receiver.busy" || pw.stat == "bus receiver.collision status"));
        // Each wire fires on what the .nd.m says it does (finding K115). Collision status reaches
        // the MAC by its high threshold of 1 alone (trigger bit set 0x10, OPC_TRIG_HIGH_THRESH),
        // the carrier reaches the deference process on both edges (0x3), and the MAC's `Frame
        // Waiting` and the deference process's `Deference Variable` on their falling edge only
        // (0x2) -- the decoding the K88 probe checked for stat_0 (sim/tools/opnet/probes/
        // k88-k89-bus/run.txt: "rising=0 falling=1").
        for (const auto& pw : inst->bus_wires) {
            INFO(pw.name << " " << pw.stat);
            if (pw.stat == "bus receiver.collision status") {
                CHECK_FALSE(pw.triggers.rising);
                CHECK_FALSE(pw.triggers.falling);
                CHECK(pw.triggers.high == 1.0);
                CHECK_FALSE(pw.triggers.low_enabled());
            } else {
                CHECK(pw.triggers.rising);
                CHECK(pw.triggers.falling);
                CHECK_FALSE(pw.triggers.high_enabled());
            }
        }
        std::size_t falling_only = 0;
        for (const auto& c : nm.connections) {
            if (c.kind != model::ConnKind::StatWire || c.src_stat.starts_with("[")) continue;
            const process::ProcessorModule* src = w.net->module(inst->module(c.src_module));
            REQUIRE(src != nullptr);
            for (const auto& ow : src->out_statwires()) {
                if (ow.src_stat != c.src_stat || ow.dest_module != inst->module(c.dst_module)) continue;
                INFO(c.name << " " << c.src_stat);
                CHECK((c.src_stat == "Ethcoax.Frame Waiting" || c.src_stat == "Ethcoax.Deference Variable"));
                CHECK_FALSE(ow.trig.rising);
                CHECK(ow.trig.falling);
                CHECK(w.net->attr(ow.wire, "rising edge trigger") == process::AttrValue{std::string("disabled")});
                CHECK(w.net->attr(ow.wire, "falling edge trigger") == process::AttrValue{std::string("enabled")});
                ++falling_only;
            }
        }
        CHECK(falling_only == 2 * rx);
    }
}

// ---- D3: ethcoax_station_adv -------------------------------------------------------------------

// Three library stations on one segment. a and b send to each other, at the same instants, so
// every first attempt collides; c sends nothing. What the reference's MAC says must follow:
//   * a frame is accepted only by the station it is addressed to, or by a promiscuous one, or
//     under broadcast (ref/src/eth_mac_v2.pr.c:309-330): c accepts nothing, a and b accept each
//     other's;
//   * a collision is counted and jammed (:1291, :1316-1317), and the backoff that follows
//     (:1452-1469) resolves it, so every frame still arrives;
//   * a station defers to a carrier it hears (eth_defer_v2 raising `Ethcoax.Deference Variable`
//     on the medium's carrier wire, which the network document's tap made): c, which never sends,
//     defers to the others.
TEST_CASE("library coax stations on a segment from a network document", "[devices][coax][d3]") {
    World w;
    model::Model doc;
    doc.name = "one segment";
    doc.link_models.push_back(coax_link());
    doc.nodes.push_back(station("a", 10, 11, 0.01));
    doc.nodes.push_back(station("b", 11, 10, 0.01));
    doc.nodes.push_back(station("c", 12, 10, -1));
    doc.links.push_back(tap("ab", "coax", "a", "b"));
    doc.links.push_back(tap("bc", "coax", "b", "c"));
    w.build(doc);
    REQUIRE(w.inst.buses.size() == 1);
    CHECK(w.inst.buses[0].taps == 3);  // b is on both links and tapped once
    for (const char* n : {"a", "b", "c"}) {
        INFO(n);
        CHECK(w.inst.device(n)->bus_wires.empty());  // every receiver wire was made from the medium
        CHECK(w.net->tap_of(w.mod(n, "bus_tx0")) == w.net->tap_of(w.mod(n, "bus_rx0")));
    }
    const auto ran = w.net->run_until(SimTime::from_seconds(0.505));
    REQUIRE(ran.has_value());
    INFO([&] {
        std::string s;
        for (const auto& e : w.net->errors()) s += "\n  " + e.message;
        return s;
    }());
    REQUIRE(w.net->errors().empty());
    const auto load_a = w.times("a", "mac", "Ethcoax.Load (packets)", 1.0);
    const auto load_b = w.times("b", "mac", "Ethcoax.Load (packets)", 1.0);
    const auto rcv_a = w.times("a", "mac", "Ethcoax.Traffic Received (packets)", 1.0);
    const auto rcv_b = w.times("b", "mac", "Ethcoax.Traffic Received (packets)", 1.0);
    // One frame every 10 ms from 10 ms on, up to 500 ms.
    CHECK(load_a.size() == 50);
    CHECK(load_b.size() == 50);
    CHECK(rcv_b.size() == load_a.size());
    CHECK(rcv_a.size() == load_b.size());
    CHECK(w.stat("c", "mac", "Ethcoax.Traffic Received (packets)").empty());
    CHECK(w.stat("c", "mac", "Ethcoax.Load (packets)").empty());
    // The first two attempts collided; both stations counted it.
    CHECK_FALSE(w.times("a", "mac", "Ethcoax.Collision Count", 1.0).empty());
    CHECK_FALSE(w.times("b", "mac", "Ethcoax.Collision Count", 1.0).empty());
    // c heard the carrier: its deference rose and fell, and it spent time deferring.
    CHECK_FALSE(w.times("c", "defer", "Ethcoax.Deference Variable", 1.0).empty());
    CHECK_FALSE(w.times("c", "defer", "Ethcoax.Deference Variable", 0.0).empty());
    CHECK_FALSE(w.stat("c", "defer", "Ethcoax.Deference Time (sec)").empty());
    // Every frame a's transmitter sent began after the frame was loaded, never before.
    const auto starts = w.times("a", "bus_tx0", "bus transmitter.busy", 1.0);
    REQUIRE_FALSE(starts.empty());
    CHECK(starts.front() >= load_a.front());
}

// ---- D3: the four bridges ----------------------------------------------------------------------

// Station a on segment s1, station b on segment s2, the bridge's port 0 on s1 and port 1 on s2 and
// every other port untapped. a sends to b every 100 ms from 1 s.
//   * the bridge maps exactly its two tapped ports (a tap is a connection,
//     bridges/bridge_dispatch_v2.pr.c:1903-1931) and treats both as shared, not point-to-point
//     (:1127-1136);
//   * with one bridge and `Switch Sim Efficiency` at its default, both ports are designated and
//     forward from the start (ethernet/src/stp.cpp, as for a switch's edge ports in
//     ethernet/tests/test_bridge.cpp), so every frame a sends reaches b;
//   * the port MACs are promiscuous ("Default (Switch)", read from the .nd.m), which is the only
//     way a frame for b is accepted by the MAC on s1 (eth_mac_v2.pr.c:321).
TEST_CASE("each library coax bridge forwards between two segments", "[devices][coax][d3][bridge]") {
    for (const char* name : {"ethcoax2_bridge_adv", "ethcoax4_bridge_adv", "ethcoax8_bridge_adv",
                             "ethcoax16_bridge_adv"}) {
        INFO(name);
        World w;
        model::Model doc;
        doc.name = "two segments";
        doc.link_models.push_back(coax_link());
        doc.nodes.push_back(station("a", 10, 11, 1.0, 0.1));
        doc.nodes.push_back(station("b", 11, 10, -1));
        model::Node br;
        br.name = "br";
        br.node_model = name;
        doc.nodes.push_back(br);
        doc.links.push_back(tap("a_br", "s1", "a", "br", "bus_tx_0"));
        doc.links.push_back(tap("b_br", "s2", "b", "br", "bus_tx_1"));
        w.build(doc);
        REQUIRE(w.inst.buses.size() == 2);
        const auto ran = w.net->run_until(SimTime::from_seconds(7.05));
        REQUIRE(ran.has_value());
        INFO([&] {
            std::string s;
            for (const auto& e : w.net->errors()) s += "\n  " + e.message;
            return s;
        }());
        REQUIRE(w.net->errors().empty());

        process::ProcessorModule* m = w.net->module(w.mod("br", "stb_bridge_functions"));
        REQUIRE(m != nullptr);
        auto* disp = dynamic_cast<ethernet::BridgeDispatch*>(m->process(m->root()));
        REQUIRE(disp != nullptr);
        const ethernet::BridgeShared& sh = disp->shared();
        CHECK(sh.num_ports == 2);
        for (const int s : sh.used_ports) {
            const ethernet::PortInfo* p = &sh.ports[static_cast<std::size_t>(s)];
            INFO("stream " << s);
            CHECK_FALSE(p->full_duplex);
            CHECK(p->link_speed == 1e7);
            CHECK(p->state == ethernet::PortState::Forwarding);
        }

        const auto sent = w.times("a", "mac", "Ethcoax.Load (packets)", 1.0);
        const auto got = w.times("b", "mac", "Ethcoax.Traffic Received (packets)", 1.0);
        // One frame every 100 ms from 1 s to 7 s.
        CHECK(sent.size() == 61);
        // The port MAC on s1 accepted every one of them, addressed to b, promiscuously.
        CHECK(w.times("br", "mac_0", "Ethcoax.Traffic Received (packets)", 1.0).size() == sent.size());
        // The relay forwarded each, and every one reached b, each after it was sent.
        CHECK(w.times("br", "stb_bridge_functions", "Bridge.Traffic Forwarded (packets)", 1.0).size() == sent.size());
        REQUIRE(got.size() == sent.size());
        for (std::size_t i = 0; i < got.size(); ++i) CHECK(got[i] > sent[i]);
        // The port MAC on s2 sent them on, after the one BPDU each port sends at 0 (288 bits).
        const auto out = w.stat("br", "mac_1", "Ethcoax.Load (bits)");
        REQUIRE(out.size() == sent.size() + 1);
        CHECK(out.front().time == SimTime{});
        CHECK(out.front().value == 288.0);
        // Nothing a frame for b carries is sent back onto s1: port 0 sent its BPDU and no more.
        CHECK(w.stat("br", "mac_0", "Ethcoax.Load (bits)").size() == 1);
    }
}

// ---- determinism -------------------------------------------------------------------------------

// The bridged network at several thread and partition counts. A bridge joins its two segments, so
// the document's grouping puts all five nodes and both media in one partition whatever is asked
// for -- which is also the only way the reference's coax MAC may run (it keeps the network's
// address pool in a file-scope variable, finding K50) -- and every statistic sample of every
// module is the same.
TEST_CASE("the bridged coax network is the same at every thread and partition count",
          "[devices][coax][determinism]") {
    const auto run = [](std::uint32_t parts, std::uint32_t threads) {
        process::NetworkConfig cfg;
        cfg.seed = 5;
        cfg.partitions = parts;
        cfg.threads = threads;
        World w(cfg);
        model::Model doc;
        doc.name = "bridged";
        doc.link_models.push_back(coax_link());
        doc.nodes.push_back(station("a", 10, 11, 0.5, 0.05));
        doc.nodes.push_back(station("b", 11, 10, 0.5, 0.07));
        doc.nodes.push_back(station("c", 12, 11, 0.5, 0.11));
        model::Node br;
        br.name = "br";
        br.node_model = "ethcoax2_bridge_adv";
        doc.nodes.push_back(br);
        doc.links.push_back(tap("a_br", "s1", "a", "br", "bus_tx_0"));
        doc.links.push_back(tap("c_a", "s1", "c", "a"));
        doc.links.push_back(tap("b_br", "s2", "b", "br", "bus_tx_1"));
        w.build(doc);
        for (const auto& [n, d] : w.inst.devices) CHECK(w.net->partition_of_node(d.node) == 0);
        const auto ran = w.net->run_until(SimTime::from_seconds(6.0));
        REQUIRE(ran.has_value());
        REQUIRE(w.net->errors().empty());
        std::ostringstream os;
        const auto dump = [&](ObjId id, std::string_view label) {
            const process::ProcessorModule* m = w.net->module(id);
            if (m == nullptr) return;
            for (const auto& rec : m->stats()) {
                os << label << ' ' << rec.name << ':';
                for (const auto& s : rec.samples) os << ' ' << s.time.ps() << '=' << s.value;
                os << '\n';
            }
        };
        for (const auto& [n, d] : w.inst.devices)
            for (const auto& [mn, id] : d.modules) dump(id, n + "." + mn);
        for (const auto& b : w.inst.buses) dump(b.medium, b.name);
        return os.str();
    };
    const std::string base = run(1, 1);
    CHECK(base.find("Ethcoax.Traffic Received (packets)") != std::string::npos);
    for (const auto& [p, t] : {std::pair{1u, 2u}, std::pair{2u, 2u}, std::pair{4u, 4u}, std::pair{1u, 8u}}) {
        INFO("partitions " << p << " threads " << t);
        CHECK(run(p, t) == base);
    }
}

// Two coax segments with no bridge between them. Nothing of the document joins them, so until
// 2026-12-31 the round-robin put each in its own partition at --partitions 2 and the run aborted at
// the first invocation of the reference's coax MAC, which keeps the network's address pool in a
// file-scope variable (finding K50). The partitioner now joins every node holding a module of a
// confined model (sim/docs/process.md 8.3c), so both segments share partition 0, the run is the
// unpartitioned one, and the instance says why the partitions asked for were not used.
TEST_CASE("two unbridged segments of the reference's coax MAC share one partition and run",
          "[devices][coax][determinism][confinement]") {
    const auto run = [](std::uint32_t parts, std::uint32_t threads) {
        process::NetworkConfig cfg;
        cfg.seed = 5;
        cfg.partitions = parts;
        cfg.threads = threads;
        World w(cfg);
        model::Model doc;
        doc.name = "two-segments";
        doc.link_models.push_back(coax_link());
        doc.nodes.push_back(station("a", 10, 11, 0.5, 0.05));
        doc.nodes.push_back(station("b", 11, 10, 0.5, 0.07));
        doc.nodes.push_back(station("c", 12, 13, 0.5, 0.11));
        doc.nodes.push_back(station("d", 13, 12, 0.5, 0.13));
        doc.links.push_back(tap("a_b", "s1", "a", "b"));
        doc.links.push_back(tap("c_d", "s2", "c", "d"));
        w.build(doc);
        for (const auto& [n, d] : w.inst.devices) {
            INFO(n);
            REQUIRE(w.net->partition_of_node(d.node) == 0);
        }
        const std::string note = w.inst.confinement_note;
        const auto ran = w.net->run_until(SimTime::from_seconds(3.0));
        REQUIRE(ran.has_value());
        REQUIRE(w.net->errors().empty());
        std::ostringstream os;
        const auto dump = [&](ObjId id, std::string_view label) {
            const process::ProcessorModule* m = w.net->module(id);
            if (m == nullptr) return;
            for (const auto& rec : m->stats()) {
                os << label << ' ' << rec.name << ':';
                for (const auto& s : rec.samples) os << ' ' << s.time.ps() << '=' << s.value;
                os << '\n';
            }
        };
        for (const auto& [n, d] : w.inst.devices)
            for (const auto& [mn, id] : d.modules) dump(id, n + "." + mn);
        for (const auto& b : w.inst.buses) dump(b.medium, b.name);
        return std::pair{os.str(), note};
    };
    const auto base = run(1, 1);
    CHECK(base.first.find("Ethcoax.Traffic Received (packets)") != std::string::npos);
    CHECK(base.second.empty());
    for (const auto& [p, t] : {std::pair{2u, 1u}, std::pair{2u, 2u}, std::pair{4u, 4u}}) {
        INFO("partitions " << p << " threads " << t);
        const auto r = run(p, t);
        CHECK(r.first == base.first);
        CHECK(r.second == "--partitions " + std::to_string(p) +
                              " gives 1 partition (2 without confinement): eth_mac_v2 keeps network-wide state in "
                              "file-scope variables, so a, b, c and d share one partition");
    }
}

// ---- what the network document refuses ---------------------------------------------------------

TEST_CASE("a network document asks for what is built, or is refused by name", "[devices][coax]") {
    const auto refused = [](const model::Model& doc) {
        World w;
        const auto all = devices();
        auto r = model::instantiate_network(*w.net, doc, all);
        REQUIRE_FALSE(r.has_value());
        return r.error();
    };
    model::Model doc;
    doc.name = "bad";
    doc.link_models.push_back(coax_link());
    doc.nodes.push_back(station("a", 10, 11, -1));
    model::Node br;
    br.name = "br";
    br.node_model = "ethcoax2_bridge_adv";
    doc.nodes.push_back(br);
    {  // a bridge has two bus transmitters, so a link that names neither is ambiguous
        model::Model d = doc;
        d.links.push_back(tap("a_br", "s1", "a", "br"));
        const auto e = refused(d);
        CHECK(e.code == model::DeviceErrc::Document);
        CHECK(e.message.find("2 untapped bus transmitters") != std::string::npos);
    }
    {  // a point-to-point link model
        model::Model d = doc;
        d.link_models[0].kind = model::LinkKind::PointToPoint;
        d.links.push_back(tap("a_br", "s1", "a", "br", "bus_tx_0"));
        CHECK(refused(d).message.find("is not a bus") != std::string::npos);
    }
    {  // an attribute for a module the node model does not have
        model::Model d = doc;
        d.nodes[0].attrs.push_back(attr("nosuch.Address", model::Value::integer(1)));
        CHECK(refused(d).message.find("names no module") != std::string::npos);
    }
    {  // a rate nowhere
        model::Model d = doc;
        d.link_models[0].rate_bps = 0;
        d.links.push_back(tap("a_br", "s1", "a", "br", "bus_tx_0"));
        CHECK(refused(d).message.find("no data rate") != std::string::npos);
    }
    {  // and attach_to_bus itself: a second tap of one transceiver, and a node in another partition
        process::NetworkConfig cfg;
        cfg.partitions = 2;
        World w(cfg);
        auto a = model::instantiate_device(*w.net, device("ethcoax_station_adv"), "a", 0);
        auto b = model::instantiate_device(*w.net, device("ethcoax_station_adv"), "b", 1);
        REQUIRE(a.has_value());
        REQUIRE(b.has_value());
        auto seg = model::add_bus_segment(*w.net, "s", 1e7, 0);
        REQUIRE(seg.has_value());
        REQUIRE(model::attach_to_bus(*w.net, *seg, *a, "bus_tx0").has_value());
        const auto again = model::attach_to_bus(*w.net, *seg, *a, "bus_tx0");
        REQUIRE_FALSE(again.has_value());
        CHECK(again.error().message.find("add_tap refused") != std::string::npos);
        const auto far = model::attach_to_bus(*w.net, *seg, *b, "bus_tx0");
        REQUIRE_FALSE(far.has_value());
        CHECK(far.error().message.find("cross-partition") != std::string::npos);
        CHECK(seg->taps == 1);
        CHECK(b->bus_wires.size() == 2);  // nothing of b's was made
        CHECK_FALSE(w.net->tap_of(b->module("bus_tx0")).has_value());
    }
}

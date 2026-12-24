// The library's WLAN devices -- `wlan_station_adv` and `wlan_eth_bridge_adv` -- built from their
// device documents, their radios put on the radio medium, and run (D3).
//
// Until 2026-12-24 both were model-complete (D1) and refused at D2: a radio transceiver mapped to
// nothing, and the receiver's `radio receiver.received power (W)` wire was checked against the
// point-to-point statistics (src/coverage.cpp). A radio of a WLAN MAC now maps to the wireless
// module's `wlan_radio_tx` / `wlan_radio_rx`, which register what the documents' wires name, and
// is created as the reference's RATX / RARX object (device_instance.cpp). The medium is outside
// the device, as a bus is: wireless::attach_to_radio_medium (wireless/device_radio.hpp) registers
// a device's radios with it.
//
// What each case asserts is what the reference's source says the device does, with the line.
//
// Our own code; the models it runs are the reference's (`wlan_dispatch`, `wlan_mac`,
// `wlan_mac_interface`, ported verbatim in refport) and ours (`bursty_source`, `sink`, the radio
// pipeline with the reference's wlan_txdel and wlan_ber stages, finding K113).
#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <memory>
#include <set>
#include <sstream>
#include <string>
#include <vector>

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include "json_codec.hpp"
#include "netlab/apps/config.hpp"
#include "netlab/ethernet/shared.hpp"
#include "netlab/kernel/event.hpp"
#include "netlab/model/coverage.hpp"
#include "netlab/model/device_instance.hpp"
#include "netlab/model/model.hpp"
#include "netlab/process/module.hpp"
#include "netlab/refport/ref_process.hpp"
#include "netlab/registry/all_models.hpp"
#include "netlab/wireless/device_radio.hpp"
#include "netlab/wireless/pipeline.hpp"

namespace fs = std::filesystem;
using namespace netlab;
using model::NodeModel;
using process::AttrValue;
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
        return out;
    }();
    return lib;
}

const NodeModel& device(std::string_view name) {
    for (const auto& m : library())
        for (const auto& nm : m.node_models)
            if (nm.name == name) return nm;
    FAIL("no device " << name);
    throw;  // unreachable
}

bool reference_order() { return kernel::default_event_order() != kernel::EventOrder::Source; }

std::vector<double> nonzero_times(const process::Network& net, ObjId module, std::string_view stat) {
    std::vector<double> out;
    if (const auto* s = net.local_stat(module, stat))
        for (const auto& sm : *s)
            if (sm.value != 0.0) out.push_back(sm.time.seconds());
    return out;
}

// Two `wlan_station_adv` built from the document, `a` at the origin sending one 1000-bit packet
// every 10 ms from t = 0.1 s to `b` ten metres away, at 11 Mbit/s on channel 1 -- the operating
// point of validation case wlan-dcf-two-station, whose reference-MAC twin built the same node
// through WlanBuilder.
// The triggers both WLAN devices' documents store on their MAC's two statistic wires, which the
// device library does not import yet (finding K115; sim/statwire-triggers imports them, and then
// this is a no-op): `rxstat` on its thresholds only, low 0.0 and high 3.16e-13 W, `txstat` on the
// falling edge only -- what a probe read on wlan_station_adv at run time
// (~/netlab-oracles/opnet/ema/refroot/wlan-statwire-triggers/NLTG1.out.head.txt) and what the
// decoded records of both .nd.m files hold. The reference's MAC needs both: it takes any
// interrupt on txstat for the end of its transmission (wlan_mac.pr.c:249), and it marks a frame
// bad only by an rxstat interrupt that comes while it transmits (:7912-7925).
void document_wire_triggers(process::Network& net, ObjId mac) {
    const auto* m = net.module(mac);
    REQUIRE(m != nullptr);
    const auto& in = m->in_statwires();
    REQUIRE(in.size() == 2);
    const AttrValue off{std::int64_t{0}};
    net.set_attr(in[0].wire, "rising edge trigger", off);
    net.set_attr(in[0].wire, "falling edge trigger", off);
    net.set_attr(in[0].wire, "low threshold trigger", AttrValue{0.0});
    net.set_attr(in[0].wire, "high threshold trigger", AttrValue{3.16e-13});
    net.set_attr(in[1].wire, "rising edge trigger", off);
}

struct Stations {
    std::unique_ptr<wireless::WirelessShared> shared = std::make_unique<wireless::WirelessShared>();
    std::unique_ptr<process::Network> net;
    std::shared_ptr<apps::AppsEnv> env = std::make_shared<apps::AppsEnv>();
    model::DeviceInstance a, b;
    wireless::RadioPort pa, pb;
    std::string attach_error;

    explicit Stations(process::NetworkConfig cfg, double distance_m = 10.0) {
        REQUIRE(shared->pipeline().replace(wireless::StageId::TxDel, refport::wlan_txdel_stage()).has_value());
        REQUIRE(shared->pipeline().replace(wireless::StageId::Ber, refport::wlan_ber_stage()).has_value());
        net = std::make_unique<process::Network>(cfg);
        // The reference's packet formats first: the wireless module registers its own `wlan_mac`
        // and `wlan_control` only when the name is free, and the reference's MAC writes the
        // reference's (refport/tests/test_wlan_mac.cpp does the same).
        REQUIRE(refport::register_wlan_formats(net->formats()).has_value());
        const auto r = registry::register_all_process_models(*net, env);
        REQUIRE(r.refusals.empty());
        net->set_sim_attr("WLAN Beacon Transmission Count", AttrValue{std::int64_t{-1}});
        net->set_sim_attr("Closure Method (non-TMM)", AttrValue{std::string("No Occlusion")});
        net->set_sim_attr("WLAN Transmission Candidacy", AttrValue{std::string("Objects Across Entire Network")});
        auto medium = wireless::add_radio_medium(*net, *shared);
        REQUIRE(medium.has_value());
        const NodeModel& nm = device("wlan_station_adv");
        auto ia = model::instantiate_device(*net, nm, "a");
        INFO((ia ? std::string() : ia.error().message));
        REQUIRE(ia.has_value());
        a = std::move(*ia);
        auto ib = model::instantiate_device(*net, nm, "b");
        REQUIRE(ib.has_value());
        b = std::move(*ib);
        wireless::StationOptions oa;
        oa.phy = wireless::PhyType::DsssLong;
        oa.data_rate_bps = 11e6;
        oa.channel = 1;
        oa.position = wireless::Position{0.0, 0.0, 0.0};
        wireless::StationOptions ob = oa;
        ob.position = wireless::Position{distance_m, 0.0, 0.0};
        auto ra = wireless::attach_to_radio_medium(*net, *shared, *medium, nm, a, "wlan_port_tx0", "wlan_port_rx0", oa);
        INFO((ra ? std::string() : ra.error()));
        REQUIRE(ra.has_value());
        pa = *ra;
        auto rb = wireless::attach_to_radio_medium(*net, *shared, *medium, nm, b, "wlan_port_tx0", "wlan_port_rx0", ob);
        REQUIRE(rb.has_value());
        pb = *rb;
        // The node model gives the MAC no address and the interface no destination; a scenario
        // does, as the reference's own capture did.
        for (ObjId mac : {a.module("wireless_lan_mac"), b.module("wireless_lan_mac")}) document_wire_triggers(*net, mac);
        net->set_attr(a.module("wireless_lan_mac"), "Address", AttrValue{std::int64_t{1}});
        net->set_attr(b.module("wireless_lan_mac"), "Address", AttrValue{std::int64_t{2}});
        net->set_attr(a.module("wlan_mac_intf"), "Destination Address", AttrValue{std::int64_t{2}});
        net->set_attr(b.module("wlan_mac_intf"), "Destination Address", AttrValue{std::int64_t{1}});
        // The library's station runs bursty_source: always ON here, one 125-byte packet every 10 ms.
        const ObjId sa = a.module("source");
        net->set_attr(sa, "Start Time", AttrValue{std::string("constant (0.1)")});
        net->set_attr(sa, "ON State Time", AttrValue{std::string("constant (1000)")});
        // START goes to OFF first (bursty_source's tr_start), so an OFF of 0 is ON at the start.
        net->set_attr(sa, "OFF State Time", AttrValue{std::string("constant (0)")});
        net->set_attr(sa, "Interarrival Time", AttrValue{std::string("constant (0.01)")});
        net->set_attr(sa, "Packet Size", AttrValue{std::string("constant (125)")});
        net->set_attr(b.module("source"), "Start Time", AttrValue{std::string("constant (1000)")});
    }
};

}  // namespace

// A document's module runs `ref:<name>` where the registry holds both that and the bare name
// (model::document_process_model). The names that rule moves are pinned here, so that a new one is
// a decision and not a side effect of registering a model: today the WLAN MAC and its interface,
// whose bare names are the wireless module's own models. The reference's MAC cannot find ours: it
// discovers its interface by the `arp` process record the reference's registers
// (ref/src/wlan_mac.pr.c:7416-7418, ref/src/wlan_mac_interface.pr.c:160-166).
TEST_CASE("a device document runs the reference's model where ours shares its name", "[devices][wlan_devices]") {
    process::Network net(process::NetworkConfig{});
    auto env = std::make_shared<apps::AppsEnv>();
    REQUIRE(registry::register_all_process_models(net, env).refusals.empty());
    std::set<std::string> moved;
    for (const auto& m : library())
        for (const auto& nm : m.node_models)
            for (const auto& mod : nm.modules)
                if (!mod.process_model.empty() && net.models().find(mod.process_model) != nullptr &&
                    net.models().find("ref:" + mod.process_model) != nullptr)
                    moved.insert(mod.process_model);
    // wlan_mac_interface in both WLAN devices; wlan_mac in the one document that runs the MAC as a
    // module of its own, a4_eth4_f2_fr4_slip4_tr4_w4_discovery_server_adv (four `wlan_mac_<n>_0`).
    CHECK(moved == std::set<std::string>{"wlan_mac", "wlan_mac_interface"});
    CHECK(model::document_process_model(net.models(), "wlan_mac_interface") == "ref:wlan_mac_interface");
    CHECK(model::document_process_model(net.models(), "sink") == "sink");
    CHECK(model::document_process_model(net.models(), "no_such_model") == "no_such_model");
    // And a station built from the document runs it.
    const NodeModel& st = device("wlan_station_adv");
    auto d = model::instantiate_device(net, st, "s");
    REQUIRE(d.has_value());
    CHECK(std::get<std::string>(*net.attr(d->module("wlan_mac_intf"), "process model")) == "ref:wlan_mac_interface");
}

TEST_CASE("the WLAN devices map their radios and their radio wires", "[devices][wlan_devices]") {
    for (const char* name : {"wlan_station_adv", "wlan_eth_bridge_adv"}) {
        INFO(name);
        const NodeModel& nm = device(name);
        CHECK(model::unbuildable_reasons(nm).empty());
        for (const auto& m : nm.modules) {
            if (model::medium_of(m) != model::Medium::Radio) continue;
            const auto t = model::transceiver_model(nm, m);
            CHECK(t.refusal.empty());
            CHECK(t.process_model == (m.kind == model::ModuleKind::Transmitter ? "wlan_radio_tx" : "wlan_radio_rx"));
            // Asked of the module alone, a radio is refused: only the device says which MAC it serves.
            CHECK_FALSE(model::transceiver_model(m).refusal.empty());
        }
    }
    // A radio that serves no WLAN MAC is refused by the MAC's name (jam_pulsed_adv's transmitter
    // is fed by jam_pulse_proc, whose pipeline is the reference's generic dra_* one).
    const NodeModel& jam = device("jam_pulsed_adv");
    bool refused = false;
    for (const auto& m : jam.modules)
        if (model::medium_of(m) == model::Medium::Radio) {
            const auto t = model::transceiver_model(jam, m);
            CHECK(t.process_model.empty());
            refused = refused || t.refusal.find("WLAN pipeline") != std::string::npos;
        }
    CHECK(refused);
}

// D3 for wlan_station_adv. What the reference says the pair does:
//   * wlan_dispatch creates the DCF MAC as its child when HCF is disabled, the default
//     (refport/ref/src/wlan_dispatch.pr.c:153-170);
//   * the MAC writes its data rate onto its transmitter's channel (wlan_mac.pr.c:1505-1509
//     reads the channel compound, and the .pr.m's 11 Mbit/s default is what it writes);
//   * every MSDU a's source hands down is delivered to b's sink after it was sent, b acknowledging
//     each (wlan_mac.pr.c:6199, wlan_rcvd_pkt_higher_layer_forward; wlan_support.ex.c:871-904).
TEST_CASE("two library wlan_station_adv devices exchange frames on the radio medium",
          "[devices][wlan_devices]") {
    Stations w({.seed = 11});
    // The transceivers are the reference's object kinds, with one channel each.
    for (const auto& [mod, type, ch] : {std::tuple{"wlan_port_tx0", ObjType::RaTx, ObjType::RaTxCh},
                                        std::tuple{"wlan_port_rx0", ObjType::RaRx, ObjType::RaRxCh}}) {
        const ObjId id = w.a.module(mod);
        REQUIRE(w.net->object(id).type == type);
        const auto comp = w.net->attr(id, "channel");
        REQUIRE(comp.has_value());
        const auto& chans = w.net->object(std::get<ObjId>(*comp)).children;
        REQUIRE(chans.size() == 1);
        CHECK(w.net->object(chans[0]).type == ch);
    }
    const bool ok = w.net->run_until(SimTime::from_seconds(0.505)).has_value();
    if (!reference_order()) {
        // Finding K72: two of the reference's WLAN MACs are refused by name under the default
        // order (refport/src/refport_wlan_models.cpp, wlan_order_refusal).
        CHECK_FALSE(ok);
        bool k72 = false;
        for (const auto& e : w.net->errors()) k72 = k72 || e.message.find("finding K72") != std::string::npos;
        CHECK(k72);
        return;
    }
    for (const auto& e : w.net->errors()) WARN(e.message);
    if (w.net->sim_ended()) WARN("ended: " << w.net->end_message());
    REQUIRE(ok);
    CHECK(w.net->errors().empty());
    CHECK_FALSE(w.net->sim_ended());
    const auto sent = nonzero_times(*w.net, w.a.module("source"), "Traffic Source.Traffic Sent (packets)");
    const auto rcvd = nonzero_times(*w.net, w.b.module("sink"), "Traffic Sink.Traffic Received (packets)");
    CHECK(sent.size() == 41);  // 0.1, 0.11, ..., 0.5
    REQUIRE(rcvd.size() == sent.size());
    for (std::size_t i = 0; i < rcvd.size(); ++i) CHECK(rcvd[i] > sent[i]);
    // The MAC wrote the 802.11b rate onto its transmitter's channel object.
    const auto comp = w.net->attr(w.a.module("wlan_port_tx0"), "channel");
    REQUIRE(comp.has_value());
    const ObjId ch = w.net->object(std::get<ObjId>(*comp)).children.at(0);
    const auto rate = w.net->attr(ch, "data rate");
    REQUIRE(rate.has_value());
    CHECK(std::get<double>(*rate) == 11e6);
    // Nothing reaches a's sink: b sends nothing.
    CHECK(nonzero_times(*w.net, w.a.module("sink"), "Traffic Sink.Traffic Received (packets)").empty());
}

// The medium is what delivers: with b fifty kilometres away its receiver never rises above the
// reception threshold, a's frames go unacknowledged and b's sink gets nothing.
TEST_CASE("a library wlan_station_adv out of range hears nothing", "[devices][wlan_devices]") {
    if (!reference_order()) SKIP("two of the reference's WLAN MACs are refused under the default order (K72)");
    Stations w({.seed = 11}, 50'000.0);
    REQUIRE(w.net->run_until(SimTime::from_seconds(0.205)).has_value());
    CHECK(nonzero_times(*w.net, w.a.module("source"), "Traffic Source.Traffic Sent (packets)").size() == 11);
    CHECK(nonzero_times(*w.net, w.b.module("sink"), "Traffic Sink.Traffic Received (packets)").empty());
}

TEST_CASE("the library wlan_station_adv pair: one result at every thread count", "[devices][wlan_devices]") {
    if (!reference_order()) SKIP("two of the reference's WLAN MACs are refused under the default order (K72)");
    auto run = [](std::uint32_t threads) {
        Stations w({.seed = 11, .threads = threads});
        REQUIRE(w.net->run_until(SimTime::from_seconds(0.305)).has_value());
        return std::pair{w.net->sim().events_executed(),
                         nonzero_times(*w.net, w.b.module("sink"), "Traffic Sink.Traffic Received (packets)")};
    };
    const auto one = run(1);
    REQUIRE(one.second.size() == 21);
    for (std::uint32_t t : {2u, 4u}) {
        const auto r = run(t);
        CHECK(r.first == one.first);
        CHECK(r.second == one.second);
    }
}

TEST_CASE("a library radio device is refused away from the medium's partition", "[devices][wlan_devices]") {
    auto shared = std::make_unique<wireless::WirelessShared>();
    process::Network net({.seed = 1, .partitions = 2, .threads = 1});
    auto env = std::make_shared<apps::AppsEnv>();
    REQUIRE(refport::register_wlan_formats(net.formats()).has_value());
    REQUIRE(registry::register_all_process_models(net, env).refusals.empty());
    auto medium = wireless::add_radio_medium(net, *shared, "radio_medium", 0);
    REQUIRE(medium.has_value());
    const NodeModel& nm = device("wlan_station_adv");
    auto d = model::instantiate_device(net, nm, "far", 1);
    REQUIRE(d.has_value());
    auto r = wireless::attach_to_radio_medium(net, *shared, *medium, nm, *d, "wlan_port_tx0", "wlan_port_rx0", {});
    REQUIRE_FALSE(r.has_value());
    CHECK(r.error().find("partition") != std::string::npos);
    // And a module that is not a radio of the device.
    auto r2 = wireless::attach_to_radio_medium(net, *shared, *medium, nm, *d, "source", "wlan_port_rx0", {});
    REQUIRE_FALSE(r2.has_value());
    CHECK(r2.error().find("not a radio transmitter") != std::string::npos);
}

namespace {

// `Wireless LAN Parameters` / <field> of a WLAN MAC module, after its declarer made the compound.
void set_wlan_param(process::Network& net, ObjId mac, std::string_view field, AttrValue v) {
    const auto* decl = net.models().declarer("wlan_dispatch");
    REQUIRE(decl != nullptr);
    REQUIRE((*decl)(net, mac).has_value());
    const auto comp = net.attr(mac, "Wireless LAN Parameters");
    REQUIRE((comp && std::holds_alternative<ObjId>(*comp)));
    net.set_attr(net.object(std::get<ObjId>(*comp)).children.at(0), field, std::move(v));
}

// A library wlan_station_adv `a` and a library wlan_eth_bridge_adv `br` ten metres apart on the
// radio medium, br's Ethernet port linked to port 0 of a library ethernet4_switch_adv `sw`, and `a`
// sending one 1000-bit packet every 10 ms from t = 0.1 s to `dest` (-1: broadcast).
struct StationAndBridge {
    std::unique_ptr<wireless::WirelessShared> shared = std::make_unique<wireless::WirelessShared>();
    std::unique_ptr<ethernet::EthShared> eth = std::make_unique<ethernet::EthShared>();
    std::unique_ptr<process::Network> net;
    std::shared_ptr<apps::AppsEnv> env = std::make_shared<apps::AppsEnv>();
    model::DeviceInstance a, br, sw;

    StationAndBridge(bool access_point, std::int64_t dest, std::uint32_t threads = 1) {
        REQUIRE(shared->pipeline().replace(wireless::StageId::TxDel, refport::wlan_txdel_stage()).has_value());
        REQUIRE(shared->pipeline().replace(wireless::StageId::Ber, refport::wlan_ber_stage()).has_value());
        net = std::make_unique<process::Network>(process::NetworkConfig{.seed = 11, .threads = threads});
        REQUIRE(refport::register_wlan_formats(net->formats()).has_value());
        REQUIRE(registry::register_all_process_models(*net, env).refusals.empty());
        ethernet::EthShared::install(*net, *eth);  // the bridge reads it at init
        net->set_sim_attr("WLAN Beacon Transmission Count", AttrValue{std::int64_t{-1}});
        net->set_sim_attr("Closure Method (non-TMM)", AttrValue{std::string("No Occlusion")});
        net->set_sim_attr("WLAN Transmission Candidacy", AttrValue{std::string("Objects Across Entire Network")});
        auto medium = wireless::add_radio_medium(*net, *shared);
        REQUIRE(medium.has_value());
        const NodeModel& st = device("wlan_station_adv");
        const NodeModel& bm = device("wlan_eth_bridge_adv");
        auto ia = model::instantiate_device(*net, st, "a");
        REQUIRE(ia.has_value());
        a = std::move(*ia);
        auto ib = model::instantiate_device(*net, bm, "br");
        INFO((ib ? std::string() : ib.error().message));
        REQUIRE(ib.has_value());
        br = std::move(*ib);
        // br's Ethernet port to port 0 of a library ethernet4_switch_adv, 100 Mbit/s.
        auto is = model::instantiate_device(*net, device("ethernet4_switch_adv"), "sw");
        REQUIRE(is.has_value());
        sw = std::move(*is);
        process::LinkAttrs la;
        la.data_rate = 1e8;
        la.delay = SimTime::from_us(1);
        REQUIRE(net->add_link("br_sw", process::LinkEnds{br.module("eth_tx_1"), br.module("eth_rx_1"),
                                                         sw.module("hub_tx_0"), sw.module("hub_rx_0")}, la)
                    .has_value());
        wireless::StationOptions oa;
        oa.data_rate_bps = 11e6;
        oa.position = wireless::Position{0.0, 0.0, 0.0};
        wireless::StationOptions ob = oa;
        ob.position = wireless::Position{10.0, 0.0, 0.0};
        auto ra = wireless::attach_to_radio_medium(*net, *shared, *medium, st, a, "wlan_port_tx0", "wlan_port_rx0", oa);
        REQUIRE(ra.has_value());
        auto rb = wireless::attach_to_radio_medium(*net, *shared, *medium, bm, br, "wlan_port_tx_1_0",
                                                   "wlan_port_rx_1_0", ob);
        INFO((rb ? std::string() : rb.error()));
        REQUIRE(rb.has_value());
        for (ObjId mac : {a.module("wireless_lan_mac"), br.module("wireless_lan_mac")}) document_wire_triggers(*net, mac);
        net->set_attr(a.module("wireless_lan_mac"), "Address", AttrValue{std::int64_t{1}});
        net->set_attr(br.module("wireless_lan_mac"), "Address", AttrValue{std::int64_t{2}});
        if (access_point) set_wlan_param(*net, br.module("wireless_lan_mac"), "Access Point Functionality",
                                         AttrValue{std::int64_t{1}});
        net->set_attr(a.module("wlan_mac_intf"), "Destination Address", AttrValue{dest});
        const ObjId sa = a.module("source");
        net->set_attr(sa, "Start Time", AttrValue{std::string("constant (0.1)")});
        net->set_attr(sa, "ON State Time", AttrValue{std::string("constant (1000)")});
        net->set_attr(sa, "OFF State Time", AttrValue{std::string("constant (0)")});
        net->set_attr(sa, "Interarrival Time", AttrValue{std::string("constant (0.01)")});
        net->set_attr(sa, "Packet Size", AttrValue{std::string("constant (125)")});
    }
};

}  // namespace

// ---- wlan_eth_bridge_adv ---------------------------------------------------------------------
//
// The bridge's WLAN MAC knows it is in a bridge by the `bridge` record its node's dispatch
// registers (wlan_mac.pr.c:7386-7400; ours registers it, ethernet/src/bridge.cpp), and the bridge
// takes the MAC for a WLAN port by the `mac_type` record the MAC registers (bridge_dispatch_v2.pr.c
// :1855-1858; wlan_mac.pr.c:7347-7368). Station a broadcasts, 21 frames from 0.1 s to 0.3 s.

namespace {
std::size_t count(const process::Network& net, ObjId module, std::string_view stat) {
    return nonzero_times(net, module, stat).size();
}
constexpr const char* kSent = "Traffic Source.Traffic Sent (packets)";
constexpr const char* kBridgeRcvd = "Bridge.Traffic Received (packets/sec)";
}  // namespace

// wlan_mac.pr.c:8415-8420: a bridge's MAC marks its own address no destination, since stations
// may pick theirs at random. So a's `Destination Address` of 2 (the bridge's) is invalid, its
// interface changes it to Random (wlan_mac_interface.pr.c:455-485), and with no other station there
// is nothing to choose: oms_auto_addr_support.ex.c:776-781 ends the simulation at a's first packet.
TEST_CASE("a library wlan_eth_bridge_adv is no destination", "[devices][wlan_devices]") {
    if (!reference_order()) SKIP("two of the reference's WLAN MACs are refused under the default order (K72)");
    StationAndBridge w(false, 2);
    REQUIRE(w.net->run_until(SimTime::from_seconds(0.305)).has_value());
    REQUIRE(w.net->sim_ended());
    CHECK(w.net->end_message().find("No random destination can be chosen after 1024 trials") != std::string::npos);
    CHECK(count(*w.net, w.a.module("source"), kSent) == 1);
    CHECK(count(*w.net, w.a.module("wireless_lan_mac"), "Wireless Lan.Data Traffic Sent (packets/sec)") == 0);
}

// wlan_mac.pr.c:6202-6219: a bridge that is not an access point drops every data frame its WLAN
// port receives, broadcasts included; nothing reaches the bridge, nothing leaves by Ethernet.
TEST_CASE("a library wlan_eth_bridge_adv that is no access point keeps the WLAN's frames off its bridge",
          "[devices][wlan_devices]") {
    if (!reference_order()) SKIP("two of the reference's WLAN MACs are refused under the default order (K72)");
    StationAndBridge w(false, -1);
    REQUIRE(w.net->run_until(SimTime::from_seconds(0.305)).has_value());
    for (const auto& e : w.net->errors()) UNSCOPED_INFO("error: " << e.message);
    REQUIRE_FALSE(w.net->sim_ended());
    CHECK(count(*w.net, w.a.module("source"), kSent) == 21);
    CHECK(count(*w.net, w.br.module("wireless_lan_mac"), "Wireless Lan.Data Traffic Rcvd (packets/sec)") == 21);
    CHECK(count(*w.net, w.br.module("stb_bridge_functions"), kBridgeRcvd) == 0);
    CHECK(count(*w.net, w.sw.module("eth_switch"), kBridgeRcvd) == 0);
}

// wlan_mac.pr.c:6094-6199: an access point sends a broadcast it receives both to its BSS and, with
// the indication ICI's addresses (:6168-6196), to its higher layer -- here the bridge, which takes
// the WLAN MAC for a port (bridge_dispatch_v2.pr.c:1855-1858, :2009-2022) and floods the frame to
// its Ethernet port, so the switch at the far end receives each of a's 21.
TEST_CASE("a library wlan_eth_bridge_adv as an access point bridges the WLAN's broadcasts to Ethernet",
          "[devices][wlan_devices]") {
    if (!reference_order()) SKIP("two of the reference's WLAN MACs are refused under the default order (K72)");
    StationAndBridge w(true, -1);
    REQUIRE(w.net->run_until(SimTime::from_seconds(0.305)).has_value());
    for (const auto& e : w.net->errors()) UNSCOPED_INFO("error: " << e.message);
    REQUIRE_FALSE(w.net->sim_ended());
    const auto sent = nonzero_times(*w.net, w.a.module("source"), kSent);
    const auto bridged = nonzero_times(*w.net, w.br.module("stb_bridge_functions"), kBridgeRcvd);
    const auto at_switch = nonzero_times(*w.net, w.sw.module("eth_switch"), kBridgeRcvd);
    REQUIRE(sent.size() == 21);
    REQUIRE(bridged.size() == 21);
    REQUIRE(at_switch.size() == 21);
    for (std::size_t i = 0; i < sent.size(); ++i) {
        CHECK(bridged[i] > sent[i]);
        CHECK(at_switch[i] > bridged[i]);
        if (i + 1 < sent.size()) CHECK(at_switch[i] < sent[i + 1]);
    }
    CHECK(count(*w.net, w.br.module("stb_bridge_functions"), "Bridge.Traffic Forwarded (packets)") == 21);
    CHECK(count(*w.net, w.br.module("stb_bridge_functions"), "Bridge.Traffic Dropped (packets)") == 0);

    // Eleven of a's 21 frames are retried once, and those are the eleven a starts at the instant
    // the access point starts a beacon. In an infrastructure BSS a station's frame goes to the
    // access point, a broadcast included (address1 is the AP's, wlan_mac.pr.c:3046-3051), so it is
    // directed and acknowledged (:3096-3129). The beacons are every 20 ms from 20 ms
    // (`AP Beacon Interval`, :8856, :4507-4510) and a sends every 10 ms from 0.1 s, so every other
    // frame starts with a beacon, on an idle medium for both. The access point is transmitting
    // when that frame reaches it and marks it bad (:7912-7925), sends no ACK, a's response timer
    // runs out and a retransmits (:4723-4760), and the retry count goes into the statistic when
    // the retransmission is acknowledged (:5610-5615).
    const auto retried = nonzero_times(*w.net, w.a.module("wireless_lan_mac"),
                                       "Wireless Lan.Retransmission Attempts (packets)");
    CHECK(retried.size() == 11);
    if (const auto* r = w.net->local_stat(w.a.module("wireless_lan_mac"), "Wireless Lan.Retransmission Attempts (packets)"))
        for (const auto& sm : *r) CHECK((sm.value == 0.0 || sm.value == 1.0));
    std::vector<double> beacons;
    for (double t : nonzero_times(*w.net, w.br.module("wireless_lan_mac"), "Wireless Lan.Management Traffic Sent (packets/sec)"))
        if (t > 0.099 && t < 0.301) beacons.push_back(t);
    REQUIRE(beacons.size() == 11);
    std::vector<double> a_starts;  // a's transmitter going busy
    if (const auto* b = w.net->local_stat(w.a.module("wlan_port_tx0"), "radio transmitter.busy"))
        for (const auto& sm : *b)
            if (sm.value == 1.0) a_starts.push_back(sm.time.seconds());
    for (std::size_t i = 0; i < beacons.size(); ++i) {
        CHECK_THAT(beacons[i], Catch::Matchers::WithinAbs(0.1 + 0.02 * static_cast<double>(i), 1e-12));
        CHECK(std::find(a_starts.begin(), a_starts.end(), beacons[i]) != a_starts.end());
        CHECK(retried[i] > beacons[i]);
        if (i + 1 < beacons.size()) CHECK(retried[i] < beacons[i + 1]);
    }
    // 21 + 11 data frames from a, and one ACK from the access point for each frame it took: 21,
    // none for a frame that reached it during its beacon.
    CHECK(count(*w.net, w.a.module("wireless_lan_mac"), "Wireless Lan.Data Traffic Sent (packets/sec)") == 32);
    CHECK(count(*w.net, w.br.module("wireless_lan_mac"), "Wireless Lan.Control Traffic Sent (packets/sec)") == 21);
}

TEST_CASE("the library station and access-point bridge: one result at every thread count", "[devices][wlan_devices]") {
    if (!reference_order()) SKIP("two of the reference's WLAN MACs are refused under the default order (K72)");
    auto run = [](std::uint32_t threads) {
        StationAndBridge w(true, -1, threads);
        REQUIRE(w.net->run_until(SimTime::from_seconds(0.305)).has_value());
        return std::pair{w.net->sim().events_executed(),
                         nonzero_times(*w.net, w.sw.module("eth_switch"), kBridgeRcvd)};
    };
    const auto one = run(1);
    REQUIRE(one.second.size() == 21);
    for (std::uint32_t t : {2u, 4u}) {
        const auto r = run(t);
        CHECK(r.first == one.first);
        CHECK(r.second == one.second);
    }
}

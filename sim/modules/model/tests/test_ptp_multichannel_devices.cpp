// The four devices of the library whose point-to-point transceivers declare four channels --
// `ethernet_station_adv`, `ethernet_rpg_station_adv`, `ethernet_pkt_analyzer_adv` and
// `ethernet8_switched_pkt_analyzer_adv` -- built from their device documents, linked, and run.
//
// Until branch sim/ptp-multichannel they were model-complete (D1) and refused at D2: our
// point-to-point transceivers carried one channel (src/coverage.cpp). They carry what they declare
// now (ethernet/src/transceiver.cpp), and a link between two four-channel ends joins channel i to
// channel i (process::Network::add_link). What the reference does with channels 1 to 3 is settled
// from its own sources (sim/docs/node-models.md section 3): each device's MAC is ethernet_mac_v2,
// which takes as its lower-layer streams only the one INTO the transmitter's channel 0 and the one
// OUT of the receiver's channel 0 (ethernet/ethernet_mac_v2.pr.c:824-834 and :849-858) and sends
// on nothing else (:1669, :2494, :2499). So the four devices' channels 1 to 3 are wired and never
// fed: every frame travels on channel 0, and channels 1 to 3 stay idle at both ends of a link even
// when the far end has them too. That is what each case asserts, of the running modules.
//
// Our own code; the models it runs are ours (`ethernet_mac_v2`, `ethernet_mac_interface`,
// `bursty_source`, `bridge_dispatch_v2`, `eth_pt_*`) and, for the RPG station, the reference's
// rpg_dispatcher.
#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <format>
#include <fstream>
#include <memory>
#include <optional>
#include <sstream>
#include <string>
#include <tuple>
#include <variant>
#include <vector>

#include <catch2/catch_test_macros.hpp>

#include "json_codec.hpp"
#include "netlab/apps/config.hpp"
#include "netlab/ethernet/bridge.hpp"
#include "netlab/ethernet/shared.hpp"
#include "netlab/ethernet/stp.hpp"
#include "netlab/model/coverage.hpp"
#include "netlab/model/device_instance.hpp"
#include "netlab/model/model.hpp"
#include "netlab/process/models.hpp"
#include "netlab/process/module.hpp"
#include "netlab/registry/all_models.hpp"
#include "netlab/wireless/builder.hpp"
#include "netlab/wireless/constants.hpp"
#include "netlab/wireless/medium.hpp"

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

constexpr const char* kFour[] = {"ethernet_station_adv", "ethernet_rpg_station_adv", "ethernet_pkt_analyzer_adv",
                                 "ethernet8_switched_pkt_analyzer_adv"};

constexpr std::string_view kTxBusy = "point-to-point transmitter.busy";
constexpr std::string_view kRxBusy = "point-to-point receiver.busy";

struct World {
    std::unique_ptr<process::Network> net;
    std::shared_ptr<apps::AppsEnv> env = std::make_shared<apps::AppsEnv>();
    std::unique_ptr<ethernet::EthShared> shared = std::make_unique<ethernet::EthShared>();
    std::vector<std::pair<std::string, model::DeviceInstance>> devs;

    explicit World(process::NetworkConfig cfg = {}) {
        net = std::make_unique<process::Network>(cfg);
        const auto r = registry::register_all_process_models(*net, env);
        REQUIRE(r.refusals.empty());
        ethernet::EthShared::install(*net, *shared);  // the bridge reads it at init
    }
    model::DeviceInstance& add(std::string_view model_name, std::string node, kernel::PartitionId part = 0) {
        auto d = model::instantiate_device(*net, device(model_name), node, part);
        INFO((d ? std::string() : d.error().message));
        REQUIRE(d.has_value());
        models.emplace_back(node, std::string(model_name));
        devs.emplace_back(std::move(node), std::move(*d));
        return devs.back().second;
    }
    const model::DeviceInstance& dev(std::string_view node) const {
        for (const auto& [n, d] : devs)
            if (n == node) return d;
        FAIL("no node " << node);
        throw;
    }
    ObjId mod(std::string_view node, std::string_view module) const {
        const ObjId id = dev(node).module(module);
        REQUIRE(id != process::kInvalidObjId);
        return id;
    }
    // A duplex 100 Mbit/s link, 1 us, between port (tx_a, rx_a) of `a` and (tx_b, rx_b) of `b`.
    void link(std::string name, std::string_view a, std::string_view tx_a, std::string_view rx_a, std::string_view b,
              std::string_view tx_b, std::string_view rx_b) {
        process::LinkAttrs la;
        la.data_rate = 1e8;
        la.delay = SimTime::from_us(1);
        REQUIRE(net->add_link(std::move(name), process::LinkEnds{mod(a, tx_a), mod(a, rx_a), mod(b, tx_b), mod(b, rx_b)}, la)
                    .has_value());
    }
    // Every ethernet_mac_v2 of every device, registered with the network's address pool before
    // the run, as the product's own builder registers the MACs it makes
    // (ethernet/src/builder.cpp:369). A MAC otherwise registers at its begsim, and with its node in
    // a second partition the pool may already have been resolved by then: the MAC then ends the
    // run by name (ethernet/src/mac.cpp:294-297; sim/docs/ethernet.md section 4). `connected` is
    // what the MAC computes: whether the transmitter its channel-0 stream feeds has a link.
    // Since the Ethernet module's network initialisation registers every MAC before the run
    // (register_mac_addresses, sim/docs/ethernet.md section 4) this is a repetition the pool
    // ignores; the cases keep it so that they also hold where a builder registers the MACs.
    void preregister() {
        for (const auto& [node, d] : devs) {
            const NodeModel* nm = &device(model_of(node));
            for (const auto& m : nm->modules) {
                if (m.process_model != "ethernet_mac_v2") continue;
                std::string tx;
                for (const auto& c : nm->connections)
                    if (c.kind == model::ConnKind::Stream && c.src_module == m.name && c.dst_index == 0)
                        for (const auto& t : nm->modules)
                            if (t.name == c.dst_module && model::medium_of(t) == model::Medium::Ptp &&
                                t.kind == model::ModuleKind::Transmitter)
                                tx = t.name;
                REQUIRE_FALSE(tx.empty());
                std::int64_t address = -1;
                if (auto v = net->attr(d.module(m.name), "MAC Parameters.Address"))
                    if (const auto* i = std::get_if<std::int64_t>(&*v)) address = *i;
                shared->addresses().register_mac(d.module(m.name), address, net->link_of(d.module(tx)).has_value());
            }
        }
    }
    std::string model_of(std::string_view node) const {
        for (const auto& [n, m] : models)
            if (n == node) return m;
        FAIL("no node " << node);
        throw;
    }
    std::vector<std::pair<std::string, std::string>> models;  // node -> device model
    // Channel k's busy statistic: channel 0's is registered under no index, channel k's under k.
    std::vector<process::Sample> busy(std::string_view node, std::string_view module, bool tx, int k) const {
        const auto* s = net->local_stat(mod(node, module), tx ? kTxBusy : kRxBusy, k == 0 ? process::kStatIndexNone : k);
        REQUIRE(s != nullptr);
        return {s->begin(), s->end()};
    }
    // Packets the node's `sink` took: one sample of 1 each (process/src/models.cpp, Sink).
    std::size_t sunk(std::string_view node) const {
        const auto* s = net->local_stat(mod(node, "sink"), "Traffic Sink.Traffic Received (packets)");
        return s ? s->size() : 0;
    }
    // Frames channel k of a transceiver took: one rising edge of its busy statistic each.
    std::size_t frames(std::string_view node, std::string_view module, bool tx, int k) const {
        std::size_t n = 0;
        for (const auto& s : busy(node, module, tx, k))
            if (s.value == 1.0) ++n;
        return n;
    }
};

// A library ethernet_station_adv with MAC address `address` whose bursty source sends `size`
// bytes to `dest` every `every` seconds from `start` (held ON for the run), or never when `start`
// is negative. The attributes are the ones the coax case sets on the coax station's identical
// upper layers (tests/test_coax_devices.cpp, `station`).
void configure_station(World& w, std::string_view node, std::int64_t address, std::int64_t dest, double start,
                       double every = 0.001, int size = 100) {
    auto& net = *w.net;
    net.set_attr(w.mod(node, "mac"), "MAC Parameters.Address", process::AttrValue{address});
    net.set_attr(w.mod(node, "eth_mac_intf"), "low dest address", process::AttrValue{dest});
    net.set_attr(w.mod(node, "eth_mac_intf"), "high dest address", process::AttrValue{dest});
    net.set_attr(w.mod(node, "bursty_gen"), "Start Time",
                 process::AttrValue{start < 0 ? std::string("constant (1000000)") : std::format("constant ({})", start)});
    net.set_attr(w.mod(node, "bursty_gen"), "OFF State Time", process::AttrValue{std::string("constant (0)")});
    net.set_attr(w.mod(node, "bursty_gen"), "ON State Time", process::AttrValue{std::string("constant (1000000)")});
    net.set_attr(w.mod(node, "bursty_gen"), "Interarrival Time",
                 process::AttrValue{std::format("constant ({})", every)});
    net.set_attr(w.mod(node, "bursty_gen"), "Packet Size", process::AttrValue{std::format("constant ({})", size)});
}

// Every channel k >= 1 of every point-to-point transceiver of `node`: registered, and never busy.
void channels_1_to_3_idle(const World& w, std::string_view node, const NodeModel& nm) {
    for (const auto& m : nm.modules) {
        if (model::medium_of(m) != model::Medium::Ptp) continue;
        const bool tx = m.kind == model::ModuleKind::Transmitter;
        for (int k = 1; k < 4; ++k) {
            INFO(node << "." << m.name << " channel " << k);
            const auto s = w.busy(node, m.name, tx, k);
            REQUIRE_FALSE(s.empty());  // the init write: the channel exists and registered its statistic
            CHECK(std::all_of(s.begin(), s.end(), [](const process::Sample& x) { return x.value == 0.0; }));
        }
    }
}

}  // namespace

// ---- structure -------------------------------------------------------------------------------

TEST_CASE("each of the four devices is built with four channels per point-to-point transceiver",
          "[devices][ptp_multichannel]") {
    for (const char* name : kFour) {
        INFO(name);
        World w;
        const NodeModel& nm = device(name);
        auto& d = w.add(name, "d");
        std::size_t seen = 0;
        for (const auto& m : nm.modules) {
            if (model::medium_of(m) != model::Medium::Ptp) continue;
            ++seen;
            const ObjId id = d.module(m.name);
            const bool tx = m.kind == model::ModuleKind::Transmitter;
            REQUIRE(w.net->object(id).type == (tx ? ObjType::PtTx : ObjType::PtRx));
            const auto comp = w.net->attr(id, "channel");
            REQUIRE(comp.has_value());
            const auto& chans = w.net->object(std::get<ObjId>(*comp)).children;
            REQUIRE(chans.size() == 4);
            for (ObjId c : chans) CHECK(w.net->object(c).type == (tx ? ObjType::PtTxCh : ObjType::PtRxCh));
        }
        CHECK(seen == (std::string_view(name) == "ethernet8_switched_pkt_analyzer_adv" ? 16u : 2u));
    }
}

TEST_CASE("a link between two four-channel ports carries each channel to the same channel",
          "[devices][ptp_multichannel][links]") {
    World w;
    w.add("ethernet_station_adv", "a");
    w.add("ethernet_station_adv", "b");
    w.link("ab", "a", "hub_tx0", "hub_rx0", "b", "hub_tx0", "hub_rx0");
    // Four carriers each way: the transmitter's output stream i reaches the far receiver's input
    // stream i.
    for (const auto& [from, to] : {std::pair{"a", "b"}, std::pair{"b", "a"}}) {
        const auto* tx = w.net->module(w.mod(from, "hub_tx0"));
        REQUIRE(tx != nullptr);
        REQUIRE(tx->out_streams().size() == 4);
        for (int i = 0; i < 4; ++i) {
            INFO(from << " channel " << i);
            CHECK(tx->out_streams()[static_cast<std::size_t>(i)].dest_module == w.mod(to, "hub_rx0"));
            CHECK(tx->out_streams()[static_cast<std::size_t>(i)].dest_index == i);
        }
    }
    // A four-channel port linked to a one-channel port (a library switch's) shares channel 0 only.
    World v;
    v.add("ethernet_station_adv", "st");
    v.add("ethernet4_switch_adv", "sw");
    v.link("st_sw", "st", "hub_tx0", "hub_rx0", "sw", "hub_tx_0", "hub_rx_0");
    const auto* tx = v.net->module(v.mod("st", "hub_tx0"));
    REQUIRE(tx->out_streams().size() == 1);
    CHECK(tx->out_streams()[0].dest_module == v.mod("sw", "hub_rx_0"));
}

// ---- what the devices do ----------------------------------------------------------------------

TEST_CASE("two library Ethernet stations send every frame on channel 0, and channels 1 to 3 stay idle",
          "[devices][ptp_multichannel][links]") {
    World w;
    w.add("ethernet_station_adv", "a");
    w.add("ethernet_station_adv", "b");
    w.link("ab", "a", "hub_tx0", "hub_rx0", "b", "hub_tx0", "hub_rx0");
    configure_station(w, "a", 1, 2, 0.001);
    configure_station(w, "b", 2, 1, -1);  // b only receives
    REQUIRE(w.net->run_until(SimTime::from_ms(50)));
    INFO(w.net->end_message());
    REQUIRE_FALSE(w.net->sim_ended());
    // a's MAC sent on its stream 2, the one into its transmitter's channel 0, and b's receiver
    // took every frame on its channel 0 and handed it to b's MAC on stream 2.
    const std::size_t sent = w.frames("a", "hub_tx0", true, 0);
    CHECK(sent >= 40);
    CHECK(w.frames("b", "hub_rx0", false, 0) == sent);
    CHECK(w.frames("b", "hub_tx0", true, 0) == 0);
    CHECK(w.sunk("b") == sent);  // and b's MAC delivered every one of them up to its sink
    channels_1_to_3_idle(w, "a", device("ethernet_station_adv"));
    channels_1_to_3_idle(w, "b", device("ethernet_station_adv"));
}

TEST_CASE("an RPG station takes a station's frames on channel 0, and channels 1 to 3 stay idle",
          "[devices][ptp_multichannel][links]") {
    World w;
    w.add("ethernet_station_adv", "st");
    w.add("ethernet_rpg_station_adv", "rpg");
    w.link("st_rpg", "st", "hub_tx0", "hub_rx0", "rpg", "hub_tx0", "hub_rx0");
    configure_station(w, "st", 1, 2, 0.001);
    w.net->set_attr(w.mod("rpg", "mac"), "MAC Parameters.Address", process::AttrValue{std::int64_t{2}});
    REQUIRE(w.net->run_until(SimTime::from_ms(50)));
    INFO(w.net->end_message());
    const std::size_t sent = w.frames("st", "hub_tx0", true, 0);
    CHECK(sent >= 40);
    CHECK(w.frames("rpg", "hub_rx0", false, 0) == sent);
    channels_1_to_3_idle(w, "st", device("ethernet_station_adv"));
    channels_1_to_3_idle(w, "rpg", device("ethernet_rpg_station_adv"));
}

// The reference's Raw Packet Generator SENDING over this product's own Ethernet MAC - finding W53.
// rpg_dispatcher.pr.c:571-601 takes two things from the record its node's MAC registered: the
// MAC's "address" and its "auto address handle", the pool every MAC of the network resolved its
// address in; rpg_mgr.pr.c:877 then asks that pool whether the row's `MAC Address` is a valid
// destination and ends the run if it is not. The reference's own example network
// RPG_Traf_Gen/self_similar_vs_exponential addresses its destinations this way (`MAC Address`
// 2 and 1, `Node Name` "Not Used"), and its arrival process is the one set here.
//
// The dispatcher asks in its third begin-of-run wave (begsim, then two zero-delay self interrupts,
// "to guarantee that lower layers will have finalized their address resolution",
// rpg_dispatcher.pr.c:625-628), so what is tested is the start-up order as much as the pool.
void rpg_row(World& w, std::string_view node, std::int64_t dest_mac) {
    auto& net = *w.net;
    const ObjId rpg = w.mod(node, "rpg");
    const ObjId row = *net.add_row(*net.add_compound(rpg, "Traffic Generation Parameters"));
    net.set_attr(row, "Start Time", process::AttrValue{0.0});
    net.set_attr(row, "Packet Size", process::AttrValue{std::string("constant (8192)")});
    net.set_attr(row, "Type of Service", process::AttrValue{std::int64_t{0}});
    const ObjId a = *net.add_row(*net.add_compound(row, "Arrival Process"));
    net.set_attr(a, "Name", process::AttrValue{std::string("PowON-PowOFF")});
    net.set_attr(a, "Average Arrival Rate", process::AttrValue{375.0});
    net.set_attr(a, "Hurst Parameter", process::AttrValue{0.8});
    net.set_attr(a, "Fractal Onset Time Scale", process::AttrValue{0.001});
    net.set_attr(a, "Source Activity Ratio", process::AttrValue{75.0});
    net.set_attr(a, "Peak-to-Mean Ratio", process::AttrValue{0.0});
    net.set_attr(a, "Average Flow Duration", process::AttrValue{0.0});
    net.set_attr(a, "Filter Window Height", process::AttrValue{std::string("N/A")});
    const ObjId d = *net.add_row(*net.add_compound(row, "Destination Information"));
    net.set_attr(d, "% Traffic", process::AttrValue{100.0});
    const ObjId n = *net.add_row(*net.add_compound(d, "Destination Name"));
    net.set_attr(n, "Node Name", process::AttrValue{std::string("Not Used")});
    net.set_attr(n, "IP Address", process::AttrValue{std::string("Not Used")});
    net.set_attr(n, "MAC Address", process::AttrValue{dest_mac});
}

std::size_t rpg_writes(const World& w, std::string_view node, std::string_view stat) {
    const auto* s = w.net->local_stat(w.mod(node, "rpg"), stat);
    std::size_t n = 0;
    if (s != nullptr)
        for (const auto& x : *s) n += x.value > 0.0 ? 1 : 0;
    return n;
}

TEST_CASE("two RPG stations addressed by MAC address send to each other over the library's own MAC",
          "[devices][ptp_multichannel][rpg][w53]") {
    World w;
    w.add("ethernet_rpg_station_adv", "s1");
    w.add("ethernet_rpg_station_adv", "s2");
    w.link("s1_s2", "s1", "hub_tx0", "hub_rx0", "s2", "hub_tx0", "hub_rx0");
    w.net->set_attr(w.mod("s1", "mac"), "MAC Parameters.Address", process::AttrValue{std::int64_t{1}});
    w.net->set_attr(w.mod("s2", "mac"), "MAC Parameters.Address", process::AttrValue{std::int64_t{2}});
    rpg_row(w, "s1", 2);
    rpg_row(w, "s2", 1);
    const bool ran = w.net->run_until(SimTime::from_seconds(2)).has_value();
    INFO(w.net->end_message());
    for (const auto& e : w.net->errors()) UNSCOPED_INFO(e.message);
    REQUIRE(ran);
    REQUIRE_FALSE(w.net->sim_ended());
    CHECK(w.net->errors().empty());
    // 375 packets a second on average; a self-similar source's two seconds are not its mean, so
    // the bound is loose. What matters is that each side sent and that the other side's
    // dispatcher took what was sent to it.
    const std::size_t sent1 = rpg_writes(w, "s1", "RPG.Traffic Sent (packets/sec)");
    const std::size_t sent2 = rpg_writes(w, "s2", "RPG.Traffic Sent (packets/sec)");
    CHECK(sent1 > 50);
    CHECK(sent2 > 50);
    CHECK(w.frames("s1", "hub_tx0", true, 0) > 50);
    CHECK(rpg_writes(w, "s2", "RPG.Traffic Received (packets/sec)") > 50);
    CHECK(rpg_writes(w, "s1", "RPG.Traffic Received (packets/sec)") > 50);
}

TEST_CASE("an RPG row addressed to a MAC address no station has ends the run in the model's words",
          "[devices][ptp_multichannel][rpg][w53]") {
    World w;
    w.add("ethernet_rpg_station_adv", "s1");
    w.add("ethernet_rpg_station_adv", "s2");
    w.link("s1_s2", "s1", "hub_tx0", "hub_rx0", "s2", "hub_tx0", "hub_rx0");
    w.net->set_attr(w.mod("s1", "mac"), "MAC Parameters.Address", process::AttrValue{std::int64_t{1}});
    w.net->set_attr(w.mod("s2", "mac"), "MAC Parameters.Address", process::AttrValue{std::int64_t{2}});
    rpg_row(w, "s1", 7);
    (void)w.net->run_until(SimTime::from_seconds(1));
    REQUIRE(w.net->sim_ended());
    // rpg_mgr.pr.c:884-887
    CHECK(w.net->end_message().find("Non-existing MAC address is provided as the destination address") !=
          std::string::npos);
}

// A switch port's MAC has an address and is not a station: the reference's MAC marks it an invalid
// destination in the pool (its START exit, `oms_aa_dest_status_set (...,
// OmsC_Aa_Invalid_Destination)`), and rpg_mgr.pr.c:877-887 refuses a row addressed to it in the
// same words as an address nobody has ("or the MAC at that address is registered as invalid
// destination (e.g. a switch MAC)").
namespace {
// s1 and s2 on ports 0 and 1 of a library four-port switch whose port 0 MAC is given address 9.
void rpg_pair_through_switch(World& w, std::int64_t s1_sends_to) {
    w.add("ethernet_rpg_station_adv", "s1");
    w.add("ethernet4_switch_adv", "sw");
    w.add("ethernet_rpg_station_adv", "s2");
    w.link("s1_sw", "s1", "hub_tx0", "hub_rx0", "sw", "hub_tx_0", "hub_rx_0");
    w.link("s2_sw", "s2", "hub_tx0", "hub_rx0", "sw", "hub_tx_1", "hub_rx_1");
    w.net->set_attr(w.mod("s1", "mac"), "MAC Parameters.Address", process::AttrValue{std::int64_t{1}});
    w.net->set_attr(w.mod("s2", "mac"), "MAC Parameters.Address", process::AttrValue{std::int64_t{2}});
    w.net->set_attr(w.mod("sw", "mac_0"), "MAC Parameters.Address", process::AttrValue{std::int64_t{9}});
    rpg_row(w, "s1", s1_sends_to);
    rpg_row(w, "s2", 1);
    w.preregister();
}
}  // namespace

TEST_CASE("two RPG stations addressed by MAC address reach each other through a library switch",
          "[devices][ptp_multichannel][rpg][w53]") {
    World w;
    rpg_pair_through_switch(w, 2);
    // The switch's ports forward after two forward delays of 2 s (ethernet/src/bridge.cpp).
    const bool ran = w.net->run_until(SimTime::from_seconds(6)).has_value();
    INFO(w.net->end_message());
    REQUIRE(ran);
    REQUIRE_FALSE(w.net->sim_ended());
    CHECK(w.net->errors().empty());
    CHECK(rpg_writes(w, "s1", "RPG.Traffic Sent (packets/sec)") > 50);
    CHECK(rpg_writes(w, "s2", "RPG.Traffic Received (packets/sec)") > 50);
    CHECK(rpg_writes(w, "s1", "RPG.Traffic Received (packets/sec)") > 50);
}

TEST_CASE("an RPG row addressed to a switch port's MAC address ends the run in the model's words",
          "[devices][ptp_multichannel][rpg][w53]") {
    World w;
    rpg_pair_through_switch(w, 9);
    (void)w.net->run_until(SimTime::from_seconds(1));
    REQUIRE(w.net->sim_ended());
    CHECK(w.net->end_message().find("registered as invalid destination (e.g. a switch MAC)") != std::string::npos);
}

// ---- the "MAC Addresses" pool across partitions (finding W53; the pool's move, B1) ----------------
// The RPG reads the pool in its third begin-of-run wave, and until the pool was frozen before the
// run it was built from the registry at that instant: every `mac` record that had published its
// "address" by then. A MAC in another partition publishes in ITS second wave, with nothing ordering
// the two partitions within the instant, so what the RPG found depended on how far the other
// partition had got. The RPG models keep network-wide C state and stay confined to one partition
// (ref_network_wide_models.inc); what is placed in the other partition here is the destination's
// MAC, which is what the pool is asked about. The result must be the one-partition result, with
// either partition holding the RPG, at every thread count.
namespace {
struct PoolRun {
    bool ended = false;
    std::string message;
    std::size_t sent = 0;
    std::size_t at_dest = 0;
    bool operator==(const PoolRun&) const = default;
};
std::ostream& operator<<(std::ostream& os, const PoolRun& r) {
    return os << "{ended " << r.ended << ", sent " << r.sent << ", at dest " << r.at_dest << ", \"" << r.message
              << "\"}";
}

// RPG station s1 (address 1) sends to `dest`; the library station st (address 2), with a silent
// source, is in the other partition when there are two.
PoolRun rpg_to_station(std::uint32_t parts, std::uint32_t threads, kernel::PartitionId rpg_part,
                       std::int64_t dest) {
    World w(process::NetworkConfig{.partitions = parts, .threads = threads});
    const kernel::PartitionId other = parts > 1 ? 1 - rpg_part : 0;
    w.add("ethernet_rpg_station_adv", "s1", parts > 1 ? rpg_part : 0);
    w.add("ethernet_station_adv", "st", other);
    w.link("s1_st", "s1", "hub_tx0", "hub_rx0", "st", "hub_tx0", "hub_rx0");
    w.net->set_attr(w.mod("s1", "mac"), "MAC Parameters.Address", process::AttrValue{std::int64_t{1}});
    configure_station(w, "st", 2, 1, -1);
    rpg_row(w, "s1", dest);
    w.preregister();
    (void)w.net->run_until(SimTime::from_seconds(1));
    PoolRun r;
    r.ended = w.net->sim_ended();
    r.message = w.net->end_message();
    r.sent = rpg_writes(w, "s1", "RPG.Traffic Sent (packets/sec)");
    r.at_dest = w.frames("st", "hub_rx0", false, 0);
    return r;
}

// s1 and s2, both RPG stations, through a library switch whose port-0 MAC has address 9; the switch
// is in the other partition when there are two.
PoolRun rpg_through_switch(std::uint32_t parts, std::uint32_t threads, kernel::PartitionId rpg_part,
                           std::int64_t s1_sends_to) {
    World w(process::NetworkConfig{.partitions = parts, .threads = threads});
    const kernel::PartitionId mine = parts > 1 ? rpg_part : 0;
    w.add("ethernet_rpg_station_adv", "s1", mine);
    w.add("ethernet4_switch_adv", "sw", parts > 1 ? 1 - rpg_part : 0);
    w.add("ethernet_rpg_station_adv", "s2", mine);
    w.link("s1_sw", "s1", "hub_tx0", "hub_rx0", "sw", "hub_tx_0", "hub_rx_0");
    w.link("s2_sw", "s2", "hub_tx0", "hub_rx0", "sw", "hub_tx_1", "hub_rx_1");
    w.net->set_attr(w.mod("s1", "mac"), "MAC Parameters.Address", process::AttrValue{std::int64_t{1}});
    w.net->set_attr(w.mod("s2", "mac"), "MAC Parameters.Address", process::AttrValue{std::int64_t{2}});
    w.net->set_attr(w.mod("sw", "mac_0"), "MAC Parameters.Address", process::AttrValue{std::int64_t{9}});
    rpg_row(w, "s1", s1_sends_to);
    rpg_row(w, "s2", 1);
    w.preregister();
    (void)w.net->run_until(SimTime::from_seconds(1));
    PoolRun r;
    r.ended = w.net->sim_ended();
    r.message = w.net->end_message();
    r.sent = rpg_writes(w, "s1", "RPG.Traffic Sent (packets/sec)");
    r.at_dest = w.frames("sw", "hub_rx_0", false, 0);
    return r;
}
}  // namespace

TEST_CASE("an RPG finds a station of another partition in the MAC address pool, at every partitioning",
          "[devices][ptp_multichannel][rpg][w53][determinism]") {
    const PoolRun base = rpg_to_station(1, 1, 0, 2);
    INFO(base.message);
    REQUIRE_FALSE(base.ended);
    REQUIRE(base.sent > 50);
    REQUIRE(base.at_dest > 50);
    for (kernel::PartitionId rpg_part : {0u, 1u})
        for (std::uint32_t threads : {1u, 2u, 4u}) {
            INFO("RPG in partition " << rpg_part << ", " << threads << " threads");
            CHECK(rpg_to_station(2, threads, rpg_part, 2) == base);
        }
}

TEST_CASE("an RPG row addressed to a switch port of another partition is refused as one, at every partitioning",
          "[devices][ptp_multichannel][rpg][w53][determinism]") {
    const PoolRun base = rpg_through_switch(1, 1, 0, 9);
    REQUIRE(base.ended);
    REQUIRE(base.message.find("registered as invalid destination (e.g. a switch MAC)") != std::string::npos);
    for (kernel::PartitionId rpg_part : {0u, 1u})
        for (std::uint32_t threads : {1u, 2u, 4u}) {
            INFO("RPG in partition " << rpg_part << ", " << threads << " threads");
            CHECK(rpg_through_switch(2, threads, rpg_part, 9) == base);
        }
}

// A station disabled from the start and enabled during the run. Its modules take nothing while it
// is disabled, begsim included (finding K154), so its MAC runs INIT at its first interrupt after the
// enable, and that is where it registers, after every other MAC's address was resolved and the
// "MAC Addresses" table frozen. That first interrupt is not the recovery: the reference's MAC takes
// no recovery interrupt ("failure intrpts" and "recovery intrpts" are "disabled" in the settings of
// ethernet/ethernet_mac_v2.pr.m, read with sim/tools/opnet/prm_attrs.py; ethernet_station_adv.nd.m
// does not set them), and neither does ours (ethernet/src/mac.cpp declares begsim and endsim only).
// It is what reaches the MAC next: here the first bit of the frame a sends at 2.001 s (it sends
// every 10 ms from 1 ms), one link delay (1 us) later, at 2.001001 s. The reference's MAC asks for
// the package in that INIT (ethernet/ethernet_mac_v2.pr.c:569, in ethernet_mac_sv_init, called from
// the INIT state's enter executives at :2210), and the package ends the run when asked for after an
// address of the category was resolved (utilities/oms/oms_auto_addr_support.ex.c:139-146); ours
// ends it in the same words. The MAC is not added to the table, and no one drew from a table that lacked
// it by mistake.
TEST_CASE("a station enabled after the start ends the run when its MAC registers, as the reference's package does",
          "[devices][ptp_multichannel][w53]") {
    World w;
    w.add("ethernet_station_adv", "a");
    w.add("ethernet_station_adv", "b");
    w.link("a_b", "a", "hub_tx0", "hub_rx0", "b", "hub_tx0", "hub_rx0");
    configure_station(w, "a", 1, 2, 0.001, 0.01);
    configure_station(w, "b", 2, 1, -1);
    const ObjId b = w.dev("b").node;
    w.net->set_attr(b, "condition", process::AttrValue{std::int64_t{0}});
    REQUIRE(w.net->recover(b, SimTime::from_seconds(2.0)).has_value());
    (void)w.net->run_until(SimTime::from_seconds(3.0));
    REQUIRE(w.net->sim_ended());
    INFO(w.net->end_message());
    CHECK(w.net->end_message().find("Incorrect function call sequence") != std::string::npos);
    CHECK(w.net->end_message().find("for the address category \"MAC Addresses\"") != std::string::npos);
    CHECK(w.net->end_time().ps() == std::int64_t{2'001'001'000'000});  // 2.001 s + 1 us
    // Before the recovery a ran: it sent, and b's MAC, in the frozen table or not, took nothing.
    CHECK(w.frames("a", "hub_tx0", true, 0) > 100);
    CHECK_FALSE(w.net->mac_addresses().find(2).has_value());
    REQUIRE(w.net->mac_addresses().find(1).has_value());
}

// Finding K221. Three WLAN stations built by wireless::WlanBuilder, addresses 1 to 3, each sending
// 1000-bit packets every 10 ms from about 0.1 s to "Random" (-2), beside a pair of library
// ethernet_station_adv (addresses 101 and 102, silent) that sits in the other partition when there
// are two. The WLAN stations draw each packet's destination from the network's MAC Addresses
// table (wireless_lan/wlan_mac_interface.pr.c:329-333, utilities/oms/oms_auto_addr_support.ex.c:
// 733-785), which holds the Ethernet pair too, as the reference's one "MAC Addresses" package holds
// every MAC of the network (wireless_lan/wlan_mac.pr.c:911, ethernet/ethernet_mac_v2.pr.c:569): a
// packet drawn for 101 or 102 goes on the air to a station no radio has and is dropped after its
// retries. Radio nodes stay in the medium's partition (wireless/builder.hpp, add_station), so what
// crosses partitions is only the table, frozen before the run, and the answer cannot depend on
// the partitioning.
struct DrawRun {
    bool ended = false;
    std::string message;
    // Per WLAN station, the MSDUs its MAC handed up (WlanMac::msdus_delivered): frames addressed
    // to it and taken, not frames it overheard ("Data Traffic Rcvd" counts those too). Not the
    // builder's sink: in a network registered by register_all_process_models "sink" is the
    // reference's (refport registers first), which a cast to the native Sink never finds.
    std::vector<std::uint64_t> delivered;
    std::vector<double> retry_drops;      // per WLAN station, "Data Dropped (Retry Threshold Exceeded)"
    bool operator==(const DrawRun&) const = default;
};

std::ostream& operator<<(std::ostream& os, const DrawRun& r) {
    os << "{ended " << r.ended << ", delivered";
    for (auto v : r.delivered) os << ' ' << v;
    os << ", retry drops";
    for (auto v : r.retry_drops) os << ' ' << v;
    return os << ", \"" << r.message.substr(0, 160) << "\"}";
}

DrawRun wlan_draws(std::uint32_t parts, std::uint32_t threads) {
    auto ws = std::make_unique<wireless::WirelessShared>();  // outlives the network
    DrawRun r;
    {
        World w(process::NetworkConfig{.partitions = parts, .threads = threads});
        const kernel::PartitionId eth = parts > 1 ? 1 : 0;
        w.add("ethernet_station_adv", "e1", eth);
        w.add("ethernet_station_adv", "e2", eth);
        w.link("e1_e2", "e1", "hub_tx0", "hub_rx0", "e2", "hub_tx0", "hub_rx0");
        configure_station(w, "e1", 101, 102, -1);
        configure_station(w, "e2", 102, 101, -1);
        wireless::WlanBuilder b(*w.net, *ws, 0);
        std::vector<wireless::StationNode> st;
        for (int i = 0; i < 3; ++i) {
            wireless::StationOptions o;
            o.address = i + 1;
            o.bss_id = wireless::kBssidNotUsed;
            o.position = wireless::Position{5.0 * i, 0, 0};
            o.data_rate_bps = 11'000'000.0;
            o.traffic_destination = -2;
            o.packet_size = "constant (1000)";
            o.interarrival = "constant (0.01)";
            o.start_time = 0.1 + 0.001 * i;
            st.push_back(b.add_station("w" + std::to_string(i + 1), o));
        }
        (void)w.net->run_until(SimTime::from_seconds(1));
        r.ended = w.net->sim_ended();
        r.message = w.net->end_message();
        for (const auto& x : st) {
            const auto* m = w.net->module(x.mac);
            const auto* mac = m ? dynamic_cast<const wireless::WlanMac*>(m->process(m->root())) : nullptr;
            r.delivered.push_back(mac ? mac->msdus_delivered() : 0);
            double d = 0.0;
            if (const auto* s = w.net->local_stat(x.mac, wireless::stat::kDroppedRetryPackets))
                for (const auto& sm : *s) d += sm.value;
            r.retry_drops.push_back(d);
        }
    }
    return r;
}

TEST_CASE("K221: WLAN stations at Random draw from a MAC Addresses table that holds another partition's Ethernet MACs, at every partitioning",
          "[devices][ptp_multichannel][k221][w53][determinism]") {
    const DrawRun base = wlan_draws(1, 1);
    INFO(base);
    REQUIRE_FALSE(base.ended);
    double drops = 0.0;
    REQUIRE(base.delivered.size() == 3);
    for (std::size_t i = 0; i < base.delivered.size(); ++i) {
        CHECK(base.delivered[i] > 0);  // each WLAN station is drawn by the others
        drops += base.retry_drops[i];
    }
    CHECK(drops > 0.0);  // and the Ethernet addresses are drawn too
    for (std::uint32_t threads : {1u, 2u, 4u}) {
        INFO("2 partitions, " << threads << " threads");
        CHECK(wlan_draws(2, threads) == base);
    }
}

// wlan_mac.pr.c:7386-7400 marks a WLAN MAC whose node runs a bridge, and :8419-8420 sets its address
// an invalid destination, so that a station drawing at random never picks it. Here the node of a
// WlanBuilder station is given the product's own bridge, as the Ethernet MAC's registration finds
// one (ethernet/src/mac.cpp, mac_pool_registration).
TEST_CASE("K221: a WLAN MAC in a node with a bridge is an invalid destination in the MAC Addresses table",
          "[devices][ptp_multichannel][k221][w53]") {
    auto ws = std::make_unique<wireless::WirelessShared>();
    World w;
    wireless::WlanBuilder b(*w.net, *ws, 0);
    wireless::StationOptions o;
    o.address = 5;
    o.start_time = -1.0;
    const auto a = b.add_station("a", o);
    o.address = 6;
    o.position = wireless::Position{10.0, 0, 0};
    (void)b.add_station("b", o);
    process::ModuleAttrs br;
    br.process_model = "bridge_dispatch_v2";
    REQUIRE(w.net->add_module(a.node, "bridge", process::ModuleKind::Processor, br).has_value());
    (void)w.net->run_until(SimTime{});
    const auto& table = w.net->mac_addresses();
    REQUIRE(table.frozen());
    const auto e5 = table.find(5);
    const auto e6 = table.find(6);
    REQUIRE(e5.has_value());
    REQUIRE(e6.has_value());
    CHECK_FALSE(e5->valid_destination);
    CHECK(e6->valid_destination);
}

TEST_CASE("a packet analyzer takes a station's frames on channel 0, and channels 1 to 3 stay idle",
          "[devices][ptp_multichannel][links]") {
    // ethernet_pkt_analyzer_adv holds ip_dispatch and our ip_arp_v4. Until 2026-12-25 its run ended
    // at t = 0 on ARP's diagnosis, before any frame (finding I23, closed): ARP did not know the
    // module-data record our ip_dispatch publishes. Now it runs, and takes the station's frames.
    World w;
    w.add("ethernet_station_adv", "st");
    w.add("ethernet_pkt_analyzer_adv", "pa");
    w.link("st_pa", "st", "hub_tx0", "hub_rx0", "pa", "hub_tx_0_0", "hub_rx_0_0");
    configure_station(w, "st", 1, 2, 0.001);
    w.net->set_attr(w.mod("pa", "mac"), "MAC Parameters.Address", process::AttrValue{std::int64_t{2}});
    REQUIRE(w.net->run_until(SimTime::from_ms(50)));
    INFO(w.net->end_message());
    REQUIRE_FALSE(w.net->sim_ended());
    const std::size_t sent = w.frames("st", "hub_tx0", true, 0);
    CHECK(sent >= 40);
    CHECK(w.frames("pa", "hub_rx_0_0", false, 0) == sent);
    channels_1_to_3_idle(w, "st", device("ethernet_station_adv"));
    channels_1_to_3_idle(w, "pa", device("ethernet_pkt_analyzer_adv"));
}

namespace {
// Two stations on ports 0 and 1 of a library ethernet8_switched_pkt_analyzer_adv, the first
// sending to the second; with two partitions the switch is in the second. Returns every busy statistic of the switch and the two stations, in
// order, for the determinism case.
std::vector<std::vector<process::Sample>> switched(World& w, kernel::PartitionId parts) {
    w.add("ethernet_station_adv", "a", 0);
    w.add("ethernet8_switched_pkt_analyzer_adv", "sw", parts > 1 ? 1 : 0);
    w.add("ethernet_station_adv", "b", 0);
    w.link("a_sw", "a", "hub_tx0", "hub_rx0", "sw", "hub_tx_0", "hub_rx_0");
    w.link("b_sw", "b", "hub_tx0", "hub_rx0", "sw", "hub_tx_1", "hub_rx_1");
    // The bridge forwards once its ports have been through two forward delays of 2 s (`Switch Sim
    // Efficiency`, ethernet/src/bridge.cpp:334-340), so a sends from 4.5 s, every 10 ms.
    configure_station(w, "a", 1, 2, 4.5, 0.01);
    configure_station(w, "b", 2, 1, -1);
    w.preregister();
    REQUIRE(w.net->run_until(SimTime::from_seconds(5.0)));
    INFO(w.net->end_message());
    REQUIRE_FALSE(w.net->sim_ended());
    std::vector<std::vector<process::Sample>> all;
    for (const char* node : {"a", "sw", "b"}) {
        const NodeModel& nm = device(std::string_view(node) == "sw" ? "ethernet8_switched_pkt_analyzer_adv"
                                                                     : "ethernet_station_adv");
        for (const auto& m : nm.modules) {
            if (model::medium_of(m) != model::Medium::Ptp) continue;
            for (int k = 0; k < 4; ++k) all.push_back(w.busy(node, m.name, m.kind == model::ModuleKind::Transmitter, k));
        }
    }
    return all;
}
}  // namespace

TEST_CASE("a switched packet analyzer forwards a station's frames to another on channel 0 only",
          "[devices][ptp_multichannel][links]") {
    World w;
    (void)switched(w, 1);
    const std::size_t sent = w.frames("a", "hub_tx0", true, 0);
    CHECK(sent >= 40);
    CHECK(w.frames("sw", "hub_rx_0", false, 0) == sent);
    // Port 1 sends a's frames and the bridge's own BPDUs, all on channel 0, and b takes them all.
    CHECK(w.frames("sw", "hub_tx_1", true, 0) > sent);
    CHECK(w.frames("b", "hub_rx0", false, 0) == w.frames("sw", "hub_tx_1", true, 0));
    CHECK(w.sunk("b") == sent);
    channels_1_to_3_idle(w, "a", device("ethernet_station_adv"));
    channels_1_to_3_idle(w, "sw", device("ethernet8_switched_pkt_analyzer_adv"));
    channels_1_to_3_idle(w, "b", device("ethernet_station_adv"));
}

TEST_CASE("the switched run is the same at every thread count and partitioning",
          "[devices][ptp_multichannel][links][determinism]") {
    std::vector<std::vector<process::Sample>> base;
    {
        World w;
        base = switched(w, 1);
    }
    REQUIRE_FALSE(base.empty());
    for (std::uint32_t parts : {1u, 2u})
        for (std::uint32_t threads : {1u, 2u, 4u}) {
            INFO(parts << " partitions, " << threads << " threads");
            World w(process::NetworkConfig{.partitions = parts, .threads = threads});
            CHECK(switched(w, parts) == base);
        }
}

// ---- unicast through a library switch or bridge (finding K117, closed) ---------------------------
// Each port MAC of a library Ethernet switch or bridge runs ethernet_mac_v2 with the node model's
// "Default (Switch)" row of `MAC Parameters`: Promiscuous Mode enabled, which is what lets a
// bridge port take a frame addressed to a station behind another port. The device document
// carries the row, and instantiate_device writes it as the MAC's own flat attributes
// `MAC Parameters.<field>` (sim/docs/node-models.md 2b).

namespace {
struct Unicast {
    std::size_t sent = 0, sunk = 0;
};
// Stations a and b on ports 0 and 1 of `dev`; a sends to b from 4.5 s, every 10 ms, once the
// bridge's ports forward (two forward delays of 2 s, ethernet/src/bridge.cpp:334-340).
// `promiscuous`, when set, is written on every port MAC after instantiation.
Unicast unicast_through(std::string_view dev, std::optional<std::int64_t> promiscuous = std::nullopt) {
    World w;
    w.add("ethernet_station_adv", "a");
    w.add(dev, "sw");
    w.add("ethernet_station_adv", "b");
    w.link("a_sw", "a", "hub_tx0", "hub_rx0", "sw", "hub_tx_0", "hub_rx_0");
    w.link("b_sw", "b", "hub_tx0", "hub_rx0", "sw", "hub_tx_1", "hub_rx_1");
    configure_station(w, "a", 1, 2, 4.5, 0.01);
    configure_station(w, "b", 2, 1, -1);
    if (promiscuous)
        for (const auto& m : device(dev).modules)
            if (m.process_model == "ethernet_mac_v2")
                w.net->set_attr(w.mod("sw", m.name), "MAC Parameters.Promiscuous Mode",
                                process::AttrValue{*promiscuous});
    w.preregister();
    REQUIRE(w.net->run_until(SimTime::from_seconds(5.0)));
    INFO(w.net->end_message());
    REQUIRE_FALSE(w.net->sim_ended());
    return {w.frames("a", "hub_tx0", true, 0), w.sunk("b")};
}
}  // namespace

TEST_CASE("a library switch and a library bridge forward unicast between two stations",
          "[devices][ptp_multichannel][k117]") {
    for (const char* dev : {"ethernet4_switch_adv", "ethernet4_bridge_adv"}) {
        INFO(dev);
        const Unicast u = unicast_through(dev);
        CHECK(u.sent >= 40);
        CHECK(u.sunk == u.sent);
    }
}

TEST_CASE("a library switch's port MACs are promiscuous by their node model's row, and a value set later wins",
          "[devices][ptp_multichannel][k117]") {
    // What the row sets: every port MAC of the switch, Promiscuous Mode 1, and a host's MAC
    // ("Default (Host)", ethernet_station_adv's) the declared 0. The device reports the row as
    // adapted to the flat attributes, on every port.
    {
        // Scoped: the reference code under the station's models allows one live Network at a time.
        World w;
        w.add("ethernet4_switch_adv", "sw");
        w.add("ethernet_station_adv", "st");
        for (int p = 0; p < 4; ++p) {
            const auto v = w.net->attr(w.mod("sw", std::format("mac_{}", p)), "MAC Parameters.Promiscuous Mode");
            REQUIRE(v.has_value());
            CHECK(std::get<std::int64_t>(*v) == 1);
        }
        std::size_t adapted = 0;
        for (const auto& a : w.dev("sw").attrs)
            if (a.attribute == "MAC Parameters" && a.how == model::AttrApplication::How::Adapted) ++adapted;
        CHECK(adapted == 4);
        const auto host = w.net->attr(w.mod("st", "mac"), "MAC Parameters.Promiscuous Mode");
        REQUIRE(host.has_value());
        CHECK(std::get<std::int64_t>(*host) == 0);
    }
    // A scenario's value written after the device was built overrides its node model's row:
    // with the port MACs set back to 0, the switch drops a's unicast frames for b, which is the
    // run K117 recorded (50 sent, none delivered).
    const Unicast u = unicast_through("ethernet4_switch_adv", 0);
    CHECK(u.sent >= 40);
    CHECK(u.sunk == 0);
}

// ---- a statistic wire on channel k ----------------------------------------------------------------

TEST_CASE("a statistic wire may name any channel a point-to-point transceiver declares",
          "[devices][ptp_multichannel][statwire]") {
    const NodeModel& st = device("ethernet_station_adv");
    const model::Module* tx = nullptr;
    for (const auto& m : st.modules)
        if (m.name == "hub_tx0") tx = &m;
    REQUIRE(tx != nullptr);
    REQUIRE(model::channel_count(*tx) == 4);
    // `[0].` is channel 0, whose statistic carries no index, as it always has.
    auto r = model::transceiver_statwire_source(*tx, "[0].point-to-point transmitter.busy");
    CHECK(r.refusal.empty());
    CHECK(r.stat == "point-to-point transmitter.busy");
    CHECK(r.index == -1);
    // `[3].` is channel 3, registered under the index 3.
    r = model::transceiver_statwire_source(*tx, "[3].point-to-point transmitter.busy");
    CHECK(r.refusal.empty());
    CHECK(r.stat == "point-to-point transmitter.busy");
    CHECK(r.index == 3);
    // A channel it does not declare is refused by number.
    r = model::transceiver_statwire_source(*tx, "[4].point-to-point transmitter.busy");
    CHECK(r.stat.empty());
    CHECK(r.refusal.find("declares 4 channels") != std::string::npos);
    // A one-channel transceiver still has channel 0 only.
    const NodeModel& hub = device("ethernet4_hub_adv");
    for (const auto& m : hub.modules)
        if (model::medium_of(m) == model::Medium::Ptp) {
            r = model::transceiver_statwire_source(m, "[1].point-to-point receiver.busy");
            CHECK(r.stat.empty());
            CHECK(r.refusal.find("only channel 0") != std::string::npos);
        }
}

TEST_CASE("a document's wire from channel k is bound to channel k's statistic", "[devices][ptp_multichannel][statwire]") {
    // The station's document, with its transmitter wire moved from channel 0 to channel 2: the
    // MAC's instat 0 then follows channel 2's busy statistic, not channel 0's.
    NodeModel nm = device("ethernet_station_adv");
    bool moved = false;
    for (auto& c : nm.connections)
        if (c.kind == model::ConnKind::StatWire && c.src_module == "hub_tx0") {
            c.src_stat = "[2].point-to-point transmitter.busy";
            moved = true;
        }
    REQUIRE(moved);
    World w;
    auto d = model::instantiate_device(*w.net, nm, "st");
    INFO((d ? std::string() : d.error().message));
    REQUIRE(d.has_value());
    REQUIRE(w.net->run_until(SimTime::from_us(1)));  // begsim: the transceivers register
    const auto* txm = w.net->module(d->module("hub_tx0"));
    REQUIRE(txm != nullptr);
    REQUIRE(txm->out_statwires().size() == 1);
    const int bound = txm->out_statwires()[0].stat_index;
    REQUIRE(bound >= 0);
    CHECK(txm->stats()[static_cast<std::size_t>(bound)].name == kTxBusy);
    CHECK(txm->stats()[static_cast<std::size_t>(bound)].dim_index == 2);
}

// ---- the transceivers' channels, one by one ---------------------------------------------------------

TEST_CASE("a frame on channel 2 is timed at channel 2's rate and delivered on stream 2", "[devices][ptp_multichannel][transceiver]") {
    // A four-channel eth_pt_tx fed on its input stream 2, linked to a four-channel eth_pt_rx whose
    // output stream 2 reaches a sink. Channel 2 of the transmitter runs at 1 Mbit/s, which the
    // link does not override because it was stated; the other channels take the link's 100 Mbit/s.
    process::Network net(process::NetworkConfig{});
    const auto r = registry::register_all_process_models(net, std::make_shared<apps::AppsEnv>());
    REQUIRE(r.refusals.empty());
    const ObjId na = *net.add_node("a");
    const ObjId nb = *net.add_node("b");
    process::ModuleAttrs src{};
    src.process_model = "simple_source";
    const ObjId source = *net.add_module(na, "source", process::ModuleKind::Processor, src);
    net.set_attr(source, "Start Time", process::AttrValue{0.001});
    net.set_attr(source, "Stop Time", process::AttrValue{0.0015});
    net.set_attr(source, "Packet Interarrival Time", process::AttrValue{std::string("constant (0.01)")});
    net.set_attr(source, "Packet Size", process::AttrValue{std::string("constant (1000)")});
    process::ModuleAttrs t{};
    t.process_model = "eth_pt_tx";
    t.channels = 4;
    const ObjId tx = *net.add_module(na, "tx", process::ModuleKind::PtTx, t);
    process::ModuleAttrs rcv{};
    rcv.process_model = "eth_pt_rx";
    rcv.channels = 4;
    const ObjId rx = *net.add_module(nb, "rx", process::ModuleKind::PtRx, rcv);
    process::ModuleAttrs sk{};
    sk.process_model = "sink";
    const ObjId sink = *net.add_module(nb, "sink", process::ModuleKind::Processor, sk);
    REQUIRE(net.add_stream(source, tx, process::StreamAttrs{0, 2, SimTime{}, process::IntrptMethod::Scheduled}));
    REQUIRE(net.add_stream(rx, sink, process::StreamAttrs{2, 0, SimTime{}, process::IntrptMethod::Scheduled}));
    const auto comp = net.attr(tx, "channel");
    REQUIRE(comp.has_value());
    const ObjId ch2 = net.object(std::get<ObjId>(*comp)).children.at(2);
    net.set_attr(ch2, "data rate", process::AttrValue{1e6});
    process::LinkAttrs la;
    la.data_rate = 1e8;
    la.delay = SimTime::from_us(1);
    REQUIRE(net.add_link("ab", process::LinkEnds{tx, process::kInvalidObjId, process::kInvalidObjId, rx}, la).has_value());
    REQUIRE(net.run_until(SimTime::from_ms(5)));

    const auto busy = [&](ObjId m, std::string_view name, int k) {
        const auto* s = net.local_stat(m, name, k == 0 ? process::kStatIndexNone : k);
        REQUIRE(s != nullptr);
        return std::vector<process::Sample>(s->begin(), s->end());
    };
    // Channel 2 of the transmitter: busy from 1 ms for 1000 bits at 1 Mbit/s, 1 ms.
    const auto tx2 = busy(tx, kTxBusy, 2);
    REQUIRE(tx2.size() == 3);  // the init write, then up and down
    CHECK(tx2[1].value == 1.0);
    CHECK(tx2[1].time == SimTime::from_ms(1));
    CHECK(tx2[2].value == 0.0);
    CHECK(tx2[2].time == SimTime::from_ms(2));
    // The receiver's channel 2 took it one link delay later, at its own rate, the link's
    // 100 Mbit/s: 10 us of reception.
    const auto rx2 = busy(rx, kRxBusy, 2);
    REQUIRE(rx2.size() == 3);
    CHECK(rx2[1].time == SimTime::from_ms(1) + SimTime::from_us(1));
    CHECK(rx2[2].time == SimTime::from_ms(1) + SimTime::from_us(11));
    // ... and handed it to the sink on its output stream 2.
    const auto* sunk = net.local_stat(sink, "Traffic Sink.Traffic Received (packets)");
    REQUIRE(sunk != nullptr);
    CHECK(sunk->size() == 1);
    // Channels 0, 1 and 3 at both ends never moved.
    for (int k : {0, 1, 3}) {
        INFO("channel " << k);
        CHECK(busy(tx, kTxBusy, k).size() == 1);
        CHECK(busy(rx, kRxBusy, k).size() == 1);
    }
}

TEST_CASE("the station's MAC sends on the stream into channel 0, wherever that stream is numbered",
          "[devices][ptp_multichannel][links]") {
    // The reference's ethernet_mac_v2 takes the stream whose index at the transmitter is 0, not its
    // own first stream to it (ethernet/ethernet_mac_v2.pr.c:824-834; :849-858 for the receiver).
    // The station's document numbers them in step (MAC stream 2 is channel 0); here they are
    // renumbered the other way round, MAC stream 2 to channel 3 and MAC stream 5 to channel 0, on
    // both sides, and a's frames must still travel on channel 0 and reach b's MAC.
    NodeModel nm = device("ethernet_station_adv");
    for (auto& c : nm.connections) {
        if (c.kind != model::ConnKind::Stream) continue;
        if (c.src_module == "mac" && c.dst_module == "hub_tx0") c.dst_index = 3 - c.dst_index;
        if (c.src_module == "hub_rx0" && c.dst_module == "mac") c.src_index = 3 - c.src_index;
    }
    World w;
    for (const char* node : {"a", "b"}) {
        auto d = model::instantiate_device(*w.net, nm, node);
        INFO((d ? std::string() : d.error().message));
        REQUIRE(d.has_value());
        w.models.emplace_back(node, "ethernet_station_adv");
        w.devs.emplace_back(node, std::move(*d));
    }
    w.link("ab", "a", "hub_tx0", "hub_rx0", "b", "hub_tx0", "hub_rx0");
    configure_station(w, "a", 1, 2, 0.001);
    configure_station(w, "b", 2, 1, -1);
    REQUIRE(w.net->run_until(SimTime::from_ms(50)));
    INFO(w.net->end_message());
    REQUIRE_FALSE(w.net->sim_ended());
    const std::size_t sent = w.frames("a", "hub_tx0", true, 0);
    CHECK(sent >= 40);
    CHECK(w.frames("b", "hub_rx0", false, 0) == sent);
    CHECK(w.sunk("b") == sent);
    channels_1_to_3_idle(w, "a", device("ethernet_station_adv"));
    channels_1_to_3_idle(w, "b", device("ethernet_station_adv"));
}

// ---- a link that fails (findings K150, K151) ---------------------------------------------------

TEST_CASE("a library ethernet16_bridge_adv takes down the port whose link fails, and only that one",
          "[devices][ptp_multichannel][links][link-failure]") {
    World w;
    w.add("ethernet_station_adv", "a");
    w.add("ethernet16_bridge_adv", "br");
    w.add("ethernet_station_adv", "b");
    w.link("a_br", "a", "hub_tx0", "hub_rx0", "br", "hub_tx_0", "hub_rx_0");
    w.link("b_br", "b", "hub_tx0", "hub_rx0", "br", "hub_tx_1", "hub_rx_1");
    configure_station(w, "a", 1, 2, 4.5, 0.01);
    configure_station(w, "b", 2, 1, -1);
    w.preregister();
    const auto lk = w.net->link_of(w.mod("br", "hub_tx_0"));
    REQUIRE(lk.has_value());
    REQUIRE(w.net->fail(*lk, SimTime::from_seconds(6.0)));
    REQUIRE(w.net->recover(*lk, SimTime::from_seconds(8.0)));
    REQUIRE(w.net->run_until(SimTime::from_seconds(7.0), false));
    INFO(w.net->end_message());
    REQUIRE_FALSE(w.net->sim_ended());
    auto* m = w.net->module(w.mod("br", "stb_bridge_functions"));
    REQUIRE(m != nullptr);
    auto* d = dynamic_cast<ethernet::BridgeDispatch*>(m->process(m->root()));
    REQUIRE(d != nullptr);
    auto* bpe = dynamic_cast<ethernet::BridgeProtocolEntity*>(m->process(d->bpe()));
    REQUIRE(bpe != nullptr);
    // The bridge knows each port's link, and the failing one is port 1's.
    bool mapped = false;
    for (const auto& p : d->shared().ports)
        if (p.used && p.port_no == 1) mapped = p.link == *lk;
    CHECK(mapped);
    CHECK(bpe->state_of(1) == ethernet::PortState::Disabled);
    CHECK(bpe->state_of(2) != ethernet::PortState::Disabled);
    // a went on sending into the failed link, which lost the frames; b took only what crossed
    // before the failure.
    CHECK(w.net->link_drops(*lk) > 0);
    const std::size_t before = w.sunk("b");
    CHECK(before > 0);
    REQUIRE(w.net->run_until(SimTime::from_seconds(14.0)));
    CHECK(bpe->state_of(1) != ethernet::PortState::Disabled);
    CHECK(w.sunk("b") > before);  // after the recovery, frames cross again
}

// ---- the library Failure Recovery node (findings K150, K151) -------------------------------------

namespace {
// A table of the library `Failure Recovery` node's module: each row names an object, a time and a
// status (0 fails, 1 recovers), as the node's attribute dialog writes them.
void failrec_rows(World& w, std::string_view node, const char* compound,
                  const std::vector<std::tuple<std::string, double, std::int64_t>>& rows) {
    auto comp = w.net->add_compound(w.mod(node, "failrec"), compound);
    REQUIRE(comp.has_value());
    for (const auto& [name, time, status] : rows) {
        auto row = w.net->add_row(*comp);
        REQUIRE(row.has_value());
        w.net->set_attr(*row, "Name", process::AttrValue{name});
        w.net->set_attr(*row, "Time", process::AttrValue{time});
        w.net->set_attr(*row, "Status", process::AttrValue{status});
    }
}

ethernet::BridgeProtocolEntity* bridge_bpe(World& w, std::string_view node) {
    auto* m = w.net->module(w.mod(node, "stb_bridge_functions"));
    REQUIRE(m != nullptr);
    auto* d = dynamic_cast<ethernet::BridgeDispatch*>(m->process(m->root()));
    REQUIRE(d != nullptr);
    auto* bpe = dynamic_cast<ethernet::BridgeProtocolEntity*>(m->process(d->bpe()));
    REQUIRE(bpe != nullptr);
    return bpe;
}
}  // namespace

TEST_CASE("the library Failure Recovery node fails and recovers a bridge's link from its link table",
          "[devices][ptp_multichannel][links][link-failure][failrec]") {
    // The case above, with the failure scheduled the reference's way: a row of the Failure Recovery
    // node's `Link Failure/Recovery Configuration`, read before the run into the link's timeline
    // (refport/src/refport_failrec.cpp). The reference's own oms_failrec then writes the link's
    // `condition` at 6 s and 8 s, which agrees with the timeline and is accepted.
    World w;
    w.add("Failure Recovery", "fr");
    w.add("ethernet_station_adv", "a");
    w.add("ethernet16_bridge_adv", "br");
    w.add("ethernet_station_adv", "b");
    w.link("a_br", "a", "hub_tx0", "hub_rx0", "br", "hub_tx_0", "hub_rx_0");
    w.link("b_br", "b", "hub_tx0", "hub_rx0", "br", "hub_tx_1", "hub_rx_1");
    configure_station(w, "a", 1, 2, 4.5, 0.01);
    configure_station(w, "b", 2, 1, -1);
    failrec_rows(w, "fr", "Link Failure/Recovery Configuration", {{"a_br", 6.0, 0}, {"a_br", 8.0, 1}});
    w.preregister();
    const auto lk = w.net->link_of(w.mod("br", "hub_tx_0"));
    REQUIRE(lk.has_value());
    REQUIRE(w.net->run_until(SimTime::from_seconds(7.0), false));
    INFO(w.net->end_message());
    REQUIRE_FALSE(w.net->sim_ended());
    REQUIRE(w.net->errors().empty());
    CHECK_FALSE(w.net->condition_at(*lk, SimTime::from_seconds(6.0)));
    CHECK(w.net->condition_at(*lk, SimTime::from_seconds(8.0)));
    auto* bpe = bridge_bpe(w, "br");
    CHECK(bpe->state_of(1) == ethernet::PortState::Disabled);
    CHECK(bpe->state_of(2) != ethernet::PortState::Disabled);
    CHECK(w.net->link_drops(*lk) > 0);
    const std::size_t before = w.sunk("b");
    CHECK(before > 0);
    REQUIRE(w.net->run_until(SimTime::from_seconds(14.0)));
    REQUIRE(w.net->errors().empty());
    CHECK(bpe->state_of(1) != ethernet::PortState::Disabled);
    CHECK(w.sunk("b") > before);
}

namespace {
// Three library bridges in a ring, br0 - br1 - br2 - br0, a station on br0 sending to one on br2,
// and the library Failure Recovery node failing br1 with its attached links (`Node Failure Mode`
// 1) at 6 s and recovering it at 9 s. Each bridge and its station in partition i % parts. Returns
// every channel-0 busy statistic of the bridges and the stations, the stations' sinks, the links'
// drops and the run's errors, in order, for the determinism case.
std::string failrec_ring(World& w, std::uint32_t parts) {
    const auto part = [parts](int i) { return kernel::PartitionId{static_cast<std::uint32_t>(i) % parts}; };
    w.add("Failure Recovery", "fr", 0);
    for (int i = 0; i < 3; ++i) w.add("ethernet16_bridge_adv", std::format("br{}", i), part(i));
    w.add("ethernet_station_adv", "a", part(0));
    w.add("ethernet_station_adv", "b", part(2));
    w.link("br0_br1", "br0", "hub_tx_0", "hub_rx_0", "br1", "hub_tx_0", "hub_rx_0");
    w.link("br1_br2", "br1", "hub_tx_1", "hub_rx_1", "br2", "hub_tx_0", "hub_rx_0");
    w.link("br2_br0", "br2", "hub_tx_1", "hub_rx_1", "br0", "hub_tx_1", "hub_rx_1");
    w.link("a_br0", "a", "hub_tx0", "hub_rx0", "br0", "hub_tx_2", "hub_rx_2");
    w.link("b_br2", "b", "hub_tx0", "hub_rx0", "br2", "hub_tx_2", "hub_rx_2");
    configure_station(w, "a", 1, 2, 4.5, 0.01);
    configure_station(w, "b", 2, 1, -1);
    w.net->set_attr(w.mod("fr", "failrec"), "Node Failure Mode", process::AttrValue{std::int64_t{1}});
    failrec_rows(w, "fr", "Node Failure/Recovery Configuration", {{"br1", 6.0, 0}, {"br1", 9.0, 1}});
    w.preregister();
    REQUIRE(w.net->run_until(SimTime::from_seconds(12.0)));
    std::string d;
    for (const auto& [node, model_name] : w.models) {
        if (model_name == "Failure Recovery") continue;
        for (const auto& m : device(model_name).modules) {
            if (model::medium_of(m) != model::Medium::Ptp) continue;
            const bool tx = m.kind == model::ModuleKind::Transmitter;
            if (!w.net->link_of(w.mod(node, m.name)).has_value()) continue;  // an unconnected port
            d += std::format("{}.{}", node, m.name);
            for (const auto& s : w.busy(node, m.name, tx, 0)) d += std::format(" {}:{}", s.time.ps(), s.value);
            d += '\n';
        }
    }
    d += std::format("sunk a {} b {}\n", w.sunk("a"), w.sunk("b"));
    for (const char* l : {"br0_br1", "br1_br2", "br2_br0", "a_br0", "b_br2"}) {
        const auto id = w.net->find_child(0, process::ObjType::LinkDuplex, l);
        REQUIRE(id.has_value());
        d += std::format("{} drops {} down@7 {}\n", l, w.net->link_drops(*id),
                         !w.net->condition_at(*id, SimTime::from_seconds(7.0)));
    }
    for (const auto& e : w.net->errors()) d += "error " + e.message + "\n";
    d += std::format("ended {}\n", w.net->sim_ended());
    return d;
}
}  // namespace

TEST_CASE("a ring of library bridges with the library Failure Recovery node runs the same at every partitioning",
          "[devices][ptp_multichannel][links][link-failure][failrec][determinism]") {
    std::string base;
    {
        World w;
        base = failrec_ring(w, 1);
    }
    INFO(base);
    REQUIRE(base.find("error ") == std::string::npos);
    REQUIRE(base.find("ended false") != std::string::npos);
    // br1 failed with its two links, and no other link did.
    const auto line_of = [&base](std::string_view link) {
        const auto at = base.find(std::format("{} drops ", link));
        REQUIRE(at != std::string::npos);
        return base.substr(at, base.find('\n', at) - at);
    };
    for (const char* l : {"br0_br1", "br1_br2"}) CHECK(line_of(l).ends_with("down@7 true"));
    for (const char* l : {"br2_br0", "a_br0", "b_br2"}) CHECK(line_of(l).ends_with("down@7 false"));
    CHECK(line_of("a_br0") == "a_br0 drops 0 down@7 false");
    for (auto [parts, threads] : {std::pair{2u, 1u}, std::pair{2u, 2u}, std::pair{3u, 1u}, std::pair{3u, 2u},
                                  std::pair{3u, 4u}}) {
        INFO("partitions " << parts << " threads " << threads);
        World w(process::NetworkConfig{.partitions = parts, .threads = threads});
        CHECK(failrec_ring(w, parts) == base);
    }
}

// ---- a node failed alone (finding K152) ---------------------------------------------------------

namespace {
// Two library stations on one link, a sending to b every 10 ms from 4.5 s, and the library Failure
// Recovery node failing b in `Node Only` mode (its default) at 6 s and recovering it at 9 s. b in
// partition 1 when there are two. Returns what b's sink took by 6, 9 and 12 s, the frames b's
// receiver timed by then, the link's drops and the conditions at 7 s, and both receivers' busy
// statistics, for the determinism case.
std::string node_only(World& w, std::uint32_t parts) {
    w.add("Failure Recovery", "fr", 0);
    w.add("ethernet_station_adv", "a", 0);
    w.add("ethernet_station_adv", "b", parts > 1 ? 1 : 0);
    w.link("a_b", "a", "hub_tx0", "hub_rx0", "b", "hub_tx0", "hub_rx0");
    configure_station(w, "a", 1, 2, 4.5, 0.01);
    configure_station(w, "b", 2, 1, -1);
    failrec_rows(w, "fr", "Node Failure/Recovery Configuration", {{"b", 6.0, 0}, {"b", 9.0, 1}});
    w.preregister();
    std::string d;
    for (double t : {6.0, 9.0, 12.0}) {
        REQUIRE(w.net->run_until(SimTime::from_seconds(t), t == 12.0));
        d += std::format("by {} sunk {} timed {}\n", t, w.sunk("b"), w.frames("b", "hub_rx0", false, 0));
    }
    const auto lk = w.net->find_child(0, process::ObjType::LinkDuplex, "a_b");
    REQUIRE(lk.has_value());
    const ObjId b_node = w.net->object(w.mod("b", "sink")).parent;
    d += std::format("drops {} link up@7 {} node up@7 {}\n", w.net->link_drops(*lk),
                     w.net->condition_at(*lk, SimTime::from_seconds(7.0)),
                     w.net->condition_at(b_node, SimTime::from_seconds(7.0)));
    for (const char* node : {"a", "b"}) {
        d += node;
        for (const auto& s : w.busy(node, "hub_rx0", false, 0)) d += std::format(" {}:{}", s.time.ps(), s.value);
        d += '\n';
    }
    for (const auto& e : w.net->errors()) d += "error " + e.message + "\n";
    d += std::format("ended {}\n", w.net->sim_ended());
    return d;
}
}  // namespace

TEST_CASE("a library station failed alone by the Failure Recovery node takes no frame until it recovers",
          "[devices][ptp_multichannel][failrec][k152]") {
    std::string base;
    {
        World w;
        base = node_only(w, 1);
    }
    INFO(base);
    REQUIRE(base.find("error ") == std::string::npos);
    REQUIRE(base.find("ended false") != std::string::npos);
    // `Node Only`: the link stays up and loses nothing; the node is down at 7 s.
    CHECK(base.find("drops 0 link up@7 true node up@7 false") != std::string::npos);
    std::size_t sunk[3] = {}, timed[3] = {};
    {
        std::size_t at = 0;
        for (int i = 0; i < 3; ++i) {
            at = base.find("sunk ", at);
            REQUIRE(at != std::string::npos);
            REQUIRE(std::sscanf(base.c_str() + at, "sunk %zu timed %zu", &sunk[i], &timed[i]) == 2);
            ++at;
        }
    }
    // The frames still arrive at b's receiver throughout -- about 300 of them during the outage --
    // but none it times between the failure and the recovery is accepted. A frame accepted at its
    // last bit just before 6 s may reach the sink at 6 s itself, hence the one.
    CHECK(timed[1] - timed[0] > 250);
    CHECK(sunk[0] > 100);
    CHECK(sunk[1] - sunk[0] <= 1);
    // From the recovery on, b takes frames again.
    CHECK(sunk[2] - sunk[1] > 250);
    for (auto [parts, threads] : {std::pair{2u, 1u}, std::pair{2u, 2u}, std::pair{2u, 4u}}) {
        INFO("partitions " << parts << " threads " << threads);
        World w(process::NetworkConfig{.partitions = parts, .threads = threads});
        CHECK(node_only(w, parts) == base);
    }
}

// ---- W54: a jammed transmission ends at the far receiver too ------------------------------------
//
// Two library stations on a library hub, joined by link objects (Network::add_link), both given a
// frame at the same instant. They collide; each MAC jams for 32 bit times and aborts its
// transmitter (ethernet_mac_v2.pr.c:2599, the TX_ABORT state). The reference's hub then sees both
// receivers fall and releases the stations after the interframe gap (ethernet_hub_v2.pr.c, state
// `hold`: RX_BUSY_LOW with num_rx_busy == 0 -> `dfr_off`). The structural rule: an aborted
// transmission occupies the far receiver for the jam and not for the frame.
//
// On this link (100 Mbit/s, 1 us): both receivers of the hub rise 1 us after the stations start,
// the collision reaches each MAC 1 us later, the jam lasts 0.32 us and the abort takes 1 us to
// arrive, so each receiver is busy for 2 us + 0.32 us = 2.32 us. The frame itself, 1000 bytes of
// payload, would hold it for more than 80 us.
TEST_CASE("a transmission a MAC jams and aborts frees the hub's receiver after the jam, on a link object",
          "[devices][ptp_multichannel][hub][w54]") {
    World w;
    w.add("ethernet_station_adv", "a");
    w.add("ethernet_station_adv", "b");
    w.add("ethernet16_hub_adv", "hub");
    w.link("a_hub", "a", "hub_tx0", "hub_rx0", "hub", "hub_tx0", "hub_rx0");
    w.link("b_hub", "b", "hub_tx0", "hub_rx0", "hub", "hub_tx1", "hub_rx1");
    configure_station(w, "a", 1, 2, 0.01, 0.001, 1000);
    configure_station(w, "b", 2, 1, 0.01, 0.001, 1000);
    for (const char* n : {"a", "b"})
        w.net->set_attr(w.mod(n, "mac"), "MAC Parameters.Operational Mode", process::AttrValue{std::int64_t{0}});
    const bool ran = w.net->run_until(SimTime::from_seconds(0.2)).has_value();
    INFO(w.net->end_message());
    for (const auto& e : w.net->errors()) UNSCOPED_INFO(e.message);
    REQUIRE(ran);
    REQUIRE_FALSE(w.net->sim_ended());

    // The stations did collide: each MAC counted it.
    for (const char* n : {"a", "b"}) {
        const auto* coll = w.net->local_stat(w.mod(n, "mac"), "Ethernet.Collision Count");
        REQUIRE(coll != nullptr);
        std::size_t count = 0;
        SimTime first{};
        for (const auto& s : *coll)
            if (s.value == 1.0 && count++ == 0) first = s.time;
        INFO("station " << n);
        REQUIRE(count >= 1);
        // The hub tells a client of the collision `link_del` after it sees it
        // (ethernet_hub_v2.pr.c, `collsn`: op_sim_time () + client_list[i].link_del), and it sees
        // it one link delay after the stations start: 2 us after the start on this link. The
        // delay is the LINK's; a link object carries it, the transceivers do not.
        CHECK(first == SimTime::from_seconds(0.01) + SimTime::from_us(2));
    }
    // The first reception of each hub receiver is that collision's, and it lasts the jam.
    for (const char* rx : {"hub_rx0", "hub_rx1"}) {
        const auto busy = w.busy("hub", rx, false, 0);
        SimTime rise{}, fall{};
        bool have_rise = false, have_fall = false;
        for (const auto& s : busy) {
            if (!have_rise && s.value == 1.0) {
                rise = s.time;
                have_rise = true;
            } else if (have_rise && !have_fall && s.value == 0.0) {
                fall = s.time;
                have_fall = true;
            }
        }
        INFO("hub receiver " << rx);
        REQUIRE(have_rise);
        REQUIRE(have_fall);
        CHECK(rise == SimTime::from_seconds(0.01) + SimTime::from_us(1));
        CHECK((fall - rise).ps() == 2'320'000);
    }
    // And the stations get through afterwards: both sinks took frames.
    CHECK(w.sunk("a") > 50);
    CHECK(w.sunk("b") > 50);
}

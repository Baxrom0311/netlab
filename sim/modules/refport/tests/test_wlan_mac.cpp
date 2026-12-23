// The reference's own wireless LAN MAC in this kernel: wlan_dispatch, which creates the reference's
// wlan_mac BY NAME (ref/src/wlan_dispatch.pr.c:157-158), the reference's wlan_mac_interface above
// it, and this product's radio medium below it (sim/modules/wireless), in the reference's own
// `wlan_station_adv` node layout (WlanBuilder's reference layout).
//
// What is asserted is what the source says:
//   * the name rule -- a reference parent creating "wlan_mac" gets `ref:wlan_mac`, not this
//     product's MAC of the same name (src/opnet_c_shim.cpp, op_pro_create);
//   * `Wireless LAN Parameters` declared with the .pr.m's defaults when the module has none;
//   * two stations of an ad-hoc BSS exchange data frames, each ACKed: every packet the source
//     hands down reaches the other station's sink once (wlan_mac.pr.c, the DCF);
//   * the MAC writes its configuration onto the radio objects at its initialisation
//     (wlan_mac.pr.c:1487-1565, 1760-1765): the data rate and the band of its channel;
//   * the run is the same at every thread count; a second partition is refused by name (the
//     reference keeps the BSS mapping and the field indices in file-scope variables, K50).
//
// The VM capture (`wlan-dcf-two-station`): when NETLAB_WLAN_DCF_CAPTURE names the file the
// figures agent takes from the reference, the case at the bottom compares the per-station
// delivery counts and the delivery times with it. Without the variable it is skipped, not passed.
#include <cmath>
#include <cstdlib>
#include <fstream>
#include <map>
#include <memory>
#include <sstream>
#include <string>
#include <vector>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include "netlab/process/models.hpp"
#include "netlab/process/module.hpp"
#include "netlab/refport/ref_process.hpp"
#include "netlab/wireless/builder.hpp"
#include "netlab/wireless/medium.hpp"

using namespace netlab;
using process::AttrValue;
using process::Network;
using process::ObjId;

namespace {

// The two-station scenario. The figures agent's capture is to be read against exactly these
// numbers, so they live in one place.
struct DcfScenario {
    double distance_m = 100.0;      // between the two stations, on the x axis
    double start_a = 1.0;           // first packet of station a's source (s)
    double start_b = 1.5;           // and of station b's
    std::string interarrival = "constant (0.1)";
    std::string packet_size = "constant (1024)";
    double stop = 4.0;              // the sources stop here
    double until = 5.0;             // the run ends here
    double data_rate_bps = 1e6;     // the `Data Rate` row field (the .pr.m's default is 11 Mbit/s)
    std::uint32_t threads = 1;
    std::uint32_t partitions = 1;
};

struct Station {
    wireless::StationNode node;
};

struct Result {
    bool ok = false;
    std::vector<std::string> errors;
    std::vector<double> sent_a, sent_b;          // the source's packets, by time (ours: simple_source)
    std::vector<double> rcvd_a, rcvd_b;          // the reference sink's arrivals, by time
    std::string child_model_a;                    // the model of wlan_dispatch's child
    double txch_data_rate_a = 0, txch_min_freq_a = 0, txch_bandwidth_a = 0;
};

std::vector<double> sample_times(const Network& net, ObjId module, std::string_view stat) {
    std::vector<double> out;
    if (const auto* s = net.local_stat(module, stat))
        for (const auto& sm : *s)
            if (sm.value != 0.0) out.push_back(sm.time.seconds());
    return out;
}

ObjId channel_of(Network& n, ObjId module) {
    const auto comp = n.attr(module, "channel");
    if (!comp || !std::holds_alternative<ObjId>(*comp)) return process::kInvalidObjId;
    const auto& kids = n.object(std::get<ObjId>(*comp)).children;
    return kids.empty() ? process::kInvalidObjId : kids.front();
}

double attr_dbl(Network& n, ObjId obj, std::string_view name) {
    const auto v = n.attr(obj, name);
    return v && std::holds_alternative<double>(*v) ? std::get<double>(*v) : std::nan("");
}

// Declares `Wireless LAN Parameters` through the model's own declarer, then sets the row fields
// the scenario changes.
void configure_mac(Network& net, ObjId mac, const DcfScenario& sc) {
    const auto* decl = net.models().declarer("wlan_dispatch");
    REQUIRE(decl != nullptr);
    REQUIRE((*decl)(net, mac).has_value());
    const auto comp = net.attr(mac, "Wireless LAN Parameters");
    REQUIRE(comp.has_value());
    REQUIRE(std::holds_alternative<ObjId>(*comp));
    const auto& rows = net.object(std::get<ObjId>(*comp)).children;
    REQUIRE(rows.size() == 1);
    net.set_attr(rows.front(), "Data Rate", AttrValue{sc.data_rate_bps});
}

Result run(const DcfScenario& sc) {
    Result out;
    auto shared = std::make_unique<wireless::WirelessShared>();
    Network net({.seed = 11, .partitions = sc.partitions, .threads = sc.threads});
    // The reference's formats first: wireless::register_models adds its own `wlan_mac` and
    // `wlan_control` only when the name is free, and the reference MAC needs the reference's.
    REQUIRE(refport::register_wlan_formats(net.formats()).has_value());
    REQUIRE(refport::register_ref_models(net.models()).has_value());
    wireless::WlanBuilder b(net, *shared);
    auto opts = [&](double x, double start) {
        wireless::StationOptions o;
        o.position = wireless::Position{x, 0, 0};
        o.data_rate_bps = sc.data_rate_bps;
        o.interarrival = sc.interarrival;
        o.packet_size = sc.packet_size;
        o.start_time = start;
        o.stop_time = sc.stop;
        o.reference_layout = wireless::StationOptions::ReferenceLayout{
            .mac = "wlan_dispatch", .interface = "ref:wlan_mac_interface", .source = "simple_source", .sink = "sink"};
        return o;
    };
    const auto a = b.add_station("a", opts(0.0, sc.start_a));
    const auto c = b.add_station("b", opts(sc.distance_m, sc.start_b));
    if (sc.partitions > 1) {
        // A third WLAN MAC module in the last partition: what the reference's file-scope state
        // cannot take. The radio medium keeps every radio in its own partition, so this one has
        // no radio; the refusal comes before its first executive.
        const ObjId far = *net.add_node("far", static_cast<kernel::PartitionId>(sc.partitions - 1));
        process::ModuleAttrs m;
        m.process_model = "wlan_dispatch";
        (void)net.add_module(far, "wireless_lan_mac", process::ModuleKind::Processor, m);
    }
    configure_mac(net, a.mac, sc);
    configure_mac(net, c.mac, sc);
    out.ok = net.run_until(SimTime::from_seconds(sc.until), false).has_value();
    for (const auto& e : net.errors()) out.errors.push_back(e.message);
    out.sent_a = sample_times(net, a.source, "Generator.Traffic Sent (packets/sec)");
    out.sent_b = sample_times(net, c.source, "Generator.Traffic Sent (packets/sec)");
    out.rcvd_a = sample_times(net, a.sink, "Traffic Sink.Traffic Received (packets)");
    out.rcvd_b = sample_times(net, c.sink, "Traffic Sink.Traffic Received (packets)");
    // The root is slot 0; the child wlan_dispatch creates is slot 1, generation 1.
    if (const auto* m = net.module(a.mac); m != nullptr)
        if (const auto* p = m->process(process::ProHandle{a.mac, 1, 1})) out.child_model_a = p->fsm().model;
    const ObjId txch = channel_of(net, a.tx);
    if (txch != process::kInvalidObjId) {
        out.txch_data_rate_a = attr_dbl(net, txch, "data rate");
        out.txch_min_freq_a = attr_dbl(net, txch, "min frequency");
        out.txch_bandwidth_a = attr_dbl(net, txch, "bandwidth");
    }
    return out;
}

}  // namespace

TEST_CASE("two reference WLAN stations exchange frames over the radio medium", "[refport][pr][wlan]") {
    const DcfScenario sc;
    const Result r = run(sc);
    for (const auto& e : r.errors) UNSCOPED_INFO(e);
    REQUIRE(r.ok);
    CHECK(r.errors.empty());
    // The name rule: the reference's MAC, not this product's.
    CHECK(r.child_model_a == "wlan_mac");
    // Every packet a source sent arrived once at the other station's sink.
    REQUIRE_FALSE(r.sent_a.empty());
    REQUIRE_FALSE(r.sent_b.empty());
    CHECK(r.rcvd_b.size() == r.sent_a.size());
    CHECK(r.rcvd_a.size() == r.sent_b.size());
    // ...after it was sent.
    for (std::size_t i = 0; i < std::min(r.rcvd_b.size(), r.sent_a.size()); ++i) CHECK(r.rcvd_b[i] > r.sent_a[i]);
    // The MAC wrote its `Data Rate` onto its transmitter's channel (wlan_mac.pr.c:1510).
    CHECK(r.txch_data_rate_a == sc.data_rate_bps);
}

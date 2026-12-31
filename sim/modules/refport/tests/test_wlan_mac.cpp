// The reference's own wireless LAN MAC in this kernel: wlan_dispatch, which creates the reference's
// wlan_mac BY NAME (ref/src/wlan_dispatch.pr.c:157-158), the reference's wlan_mac_interface above
// it, and this product's radio medium below it (sim/modules/wireless), in the reference's own
// `wlan_station_adv` node layout (WlanBuilder's reference layout).
//
// The operating point is the validation case `wlan-dcf-two-station`'s, whose reference side is
// twenty runs of the reference simulator (sim/validation/reference/wlan-dcf-two-station/opnet.ref):
// two 802.11b stations 10 m apart, no access point, every WLAN parameter at its default (11 Mbit/s,
// channel 1, 0.005 W), station `a` sending one 1000-bit MSDU every 10 ms to `b` from t = 0.1 s.
// What is asserted is what the source says and what the capture measured:
//   * the name rule -- a reference parent creating "wlan_mac" gets `ref:wlan_mac`, not this
//     product's MAC of the same name (src/opnet_c_shim.cpp, op_pro_create);
//   * every MSDU is delivered to b's sink once, and b's smallest MAC delay is the capture's
//     0.00030330606060502 s (3336 bits at 11 Mbit/s and a 10 m crossing);
//   * the MAC wrote its configuration onto its radio objects at its initialisation
//     (wlan_mac.pr.c:1487-1565, 1686-1765): the data rate, and channel 1's band;
//   * the run is the same at every thread count; a WLAN MAC in a second partition is refused by
//     name (file-scope state, finding K50);
//   * two WLAN MACs in one network need the reference's order of one instant (finding K72,
//     closed: it is the kernel's, and the refusal by name that stood here under the old order
//     went with the finding).
#include <cmath>
#include <cstdio>
#include <memory>
#include <string>
#include <vector>

#include <catch2/catch_test_macros.hpp>

#include "netlab/kernel/event.hpp"
#include "netlab/process/module.hpp"
#include "netlab/refport/ref_process.hpp"
#include "netlab/refport/ref_wlan_power.h"
#include "netlab/wireless/builder.hpp"
#include "netlab/wireless/medium.hpp"

using namespace netlab;
using process::AttrValue;
using process::Network;
using process::ObjId;

namespace {

struct DcfScenario {
    double distance_m = 10.0;
    double start_s = 0.1;
    double interval_s = 0.01;
    double payload_bits = 1000.0;
    double until_s = 1.005;
    std::uint32_t threads = 1;
    std::uint32_t partitions = 1;
    bool reference_stages = true;
    bool hcf = false;  // `HCF Parameters` / `Status` enabled: wlan_dispatch creates wlan_mac_hcf
};

struct Result {
    bool ok = false;
    std::vector<std::string> errors;
    std::string end_message;
    std::vector<double> sent_a;   // a's source, one sample per packet
    std::vector<double> rcvd_b;   // b's sink, one sample per packet
    std::vector<double> delay_b;  // b's MAC, `Wireless Lan.Delay (sec)`
    std::vector<double> retx_a;   // a's MAC, `Wireless Lan.Retransmission Attempts (packets)`
    double ack_air_s = 0;         // b's transmitter busy time per ACK (one ACK a frame)
    std::string child_model_a;
    double txch_data_rate_a = 0, txch_min_freq_a = 0, txch_bandwidth_a = 0;
    process::StatwireTriggers rxstat_a;  // a's `rxstat` (instat 0) after the run
    process::StatwireTriggers txstat_a;  // a's `txstat` (instat 1)
    std::uint64_t events = 0;
    // The reception end time in b's receiver state after the run (WlanT_Rx_State_Info::rx_end_time),
    // which only the reference's wlan_power stage writes (finding W35); -1 when there is no state.
    double rx_end_b = -1;
};

std::vector<double> sample_times(const Network& net, ObjId module, std::string_view stat) {
    std::vector<double> out;
    if (const auto* s = net.local_stat(module, stat))
        for (const auto& sm : *s)
            if (sm.value != 0.0) out.push_back(sm.time.seconds());
    return out;
}

std::vector<double> sample_values(const Network& net, ObjId module, std::string_view stat) {
    std::vector<double> out;
    if (const auto* s = net.local_stat(module, stat))
        for (const auto& sm : *s) out.push_back(sm.value);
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

Result run(const DcfScenario& sc) {
    Result out;
    auto shared = std::make_unique<wireless::WirelessShared>();
    // The reference's own txdel and ber, which take the rate a frame was sent at from its
    // `Tx Data Rate` field (finding K113). `reference_stages` off is the kernel's txdel.
    if (sc.reference_stages) {
        // The reference's wlan_txdel, wlan_ber and wlan_power (findings K113 and W35).
        REQUIRE(refport::install_wlan_stages(*shared).has_value());
    }
    Network net({.seed = 1415, .partitions = sc.partitions, .threads = sc.threads});
    // The reference's formats first: wireless::register_models adds its own `wlan_mac` and
    // `wlan_control` only when the name is free, and the reference MAC needs the reference's.
    REQUIRE(refport::register_wlan_formats(net.formats()).has_value());
    REQUIRE(refport::register_ref_models(net.models()).has_value());
    // The capture's three simulation attributes; the MAC reads the last (wlan_mac.pr.c:1004),
    // "Periodic" is -1 (wlan_support.h:184). The other two are the pipeline's, and this
    // product's pipeline is configured by the builder instead.
    net.set_sim_attr("WLAN Beacon Transmission Count", AttrValue{std::int64_t{-1}});
    net.set_sim_attr("Closure Method (non-TMM)", AttrValue{std::string("No Occlusion")});
    net.set_sim_attr("WLAN Transmission Candidacy", AttrValue{std::string("Objects Across Entire Network")});
    wireless::WlanBuilder b(net, *shared);
    char ia[64], pk[64];
    std::snprintf(ia, sizeof ia, "constant (%.17g)", sc.interval_s);
    std::snprintf(pk, sizeof pk, "constant (%.17g)", sc.payload_bits);
    auto opts = [&](std::int64_t address, double x, double start) {
        wireless::StationOptions o;
        o.address = address;
        o.position = wireless::Position{x, 0, 0};
        o.data_rate_bps = 11e6;
        o.interarrival = ia;
        o.packet_size = pk;
        o.start_time = start;
        o.reference_layout = wireless::StationOptions::ReferenceLayout{
            .mac = "wlan_dispatch", .interface = "ref:wlan_mac_interface", .source = "simple_source", .sink = "sink"};
        return o;
    };
    const auto a = b.add_station("a", opts(1, 0.0, sc.start_s));
    // b is present and idle: the reference's bursty_source default never starts.
    const auto c = b.add_station("b", opts(2, sc.distance_m, sc.until_s * 10.0 + 1.0));
    net.set_attr(a.mac_if, "Destination Address", AttrValue{std::int64_t{2}});
    net.set_attr(c.mac_if, "Destination Address", AttrValue{std::int64_t{1}});
    if (sc.hcf) {
        // wlan_dispatch.pr.c:153-162 reads `Wireless LAN Parameters` / `HCF Parameters` / `Status`
        // and creates wlan_mac_hcf when it is enabled. The compound exists once the declarer ran.
        for (const ObjId mac : {a.mac, c.mac}) {
            const auto* decl = net.models().declarer("wlan_dispatch");
            REQUIRE(decl != nullptr);
            REQUIRE((*decl)(net, mac).has_value());
            const auto params = net.attr(mac, "Wireless LAN Parameters");
            REQUIRE((params && std::holds_alternative<ObjId>(*params)));
            const ObjId row = net.object(std::get<ObjId>(*params)).children.at(0);
            const auto hcf = net.attr(row, "HCF Parameters");
            REQUIRE((hcf && std::holds_alternative<ObjId>(*hcf)));
            net.set_attr(net.object(std::get<ObjId>(*hcf)).children.at(0), "Status", AttrValue{std::int64_t{1}});
        }
    }
    if (sc.partitions > 1) {
        // A third WLAN MAC in the last partition: what the reference's file-scope state cannot
        // take. The radio medium keeps every radio in its own partition, so this one has none.
        const ObjId far = *net.add_node("far", static_cast<kernel::PartitionId>(sc.partitions - 1));
        process::ModuleAttrs m;
        m.process_model = "wlan_dispatch";
        (void)net.add_module(far, "wireless_lan_mac", process::ModuleKind::Processor, m);
    }
    out.ok = net.run_until(SimTime::from_seconds(sc.until_s), false).has_value();
    for (const auto& e : net.errors()) out.errors.push_back(e.message);
    out.end_message = net.end_message();
    out.events = net.sim().events_executed();
    if (void* st = net.object_state(shared->radio(c.rx_radio).channel_obj); st != nullptr) {
        NlWlanRxTimes t{};
        nl_wlan_power_rx_times(st, &t);
        out.rx_end_b = t.rx_end_time;
    }
    out.sent_a = sample_times(net, a.source, "Generator.Traffic Sent (packets/sec)");
    out.rcvd_b = sample_times(net, c.sink, "Traffic Sink.Traffic Received (packets)");
    out.delay_b = sample_values(net, c.mac, "Wireless Lan.Delay (sec)");
    out.retx_a = sample_values(net, a.mac, "Wireless Lan.Retransmission Attempts (packets)");
    if (const auto* busy = net.local_stat(c.tx, "radio transmitter.busy")) {
        double on = -1, total = 0;
        std::size_t n = 0;
        for (const auto& sm : *busy) {
            if (sm.value != 0.0 && on < 0) on = sm.time.seconds();
            if (sm.value == 0.0 && on >= 0) {
                total += sm.time.seconds() - on;
                ++n;
                on = -1;
            }
        }
        out.ack_air_s = n > 0 ? total / static_cast<double>(n) : 0.0;
    }
    // The root is slot 0; the child wlan_dispatch creates is slot 1, generation 1.
    if (const auto* m = net.module(a.mac); m != nullptr)
        if (const auto* p = m->process(process::ProHandle{a.mac, 1, 1})) out.child_model_a = p->fsm().model;
    if (const auto* m = net.module(a.mac); m != nullptr && m->in_statwires().size() >= 2) {
        if (const auto* w = net.statwire(m->in_statwires()[0].wire)) out.rxstat_a = w->attrs.triggers;
        if (const auto* w = net.statwire(m->in_statwires()[1].wire)) out.txstat_a = w->attrs.triggers;
    }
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
    for (const auto& e : r.errors) WARN(e);
    if (!r.end_message.empty()) WARN("ended: " << r.end_message);
    REQUIRE(r.ok);
    CHECK(r.errors.empty());
    CHECK(r.end_message.empty());
    // The name rule: the reference's MAC, not this product's.
    CHECK(r.child_model_a == "wlan_mac");
    // 0.1 s to 1 s, one every 10 ms: 91 MSDUs, and each reached b's sink once, after it was sent.
    CHECK(r.sent_a.size() == 91);
    REQUIRE(r.rcvd_b.size() == r.sent_a.size());
    for (std::size_t i = 0; i < r.rcvd_b.size(); ++i) CHECK(r.rcvd_b[i] > r.sent_a[i]);
    // The capture's `b.wireless_lan_mac|Wireless Lan.Delay (sec)|min`, the same in all twenty
    // runs: 3336 bits at 11 Mbit/s plus 10 m at 3.0e8 m/s.
    REQUIRE_FALSE(r.delay_b.empty());
    double least = r.delay_b.front();
    for (double d : r.delay_b) least = std::min(least, d);
    CHECK(std::abs(least - 0.00030330606060502001) <= 2e-12);
    // The MAC wrote its `Data Rate` and channel 1's band onto its transmitter's channel
    // (wlan_mac.pr.c:1510, :1760-1765): 2401 MHz and 22 000 kHz, the units the reference's
    // channel attributes are in.
    CHECK(r.txch_data_rate_a == 11e6);
    CHECK(r.txch_min_freq_a == 2401.0);
    CHECK(r.txch_bandwidth_a == 22000.0);
    // b's only transmissions are ACKs, which the MAC sends at 1 Mbit/s (its control rate for an
    // 11b station) and announces only in the frame's `Tx Data Rate`: 304 bits take 304 us.
    CHECK(std::abs(r.ack_air_s - 304e-6) <= 1e-12);
    // The statistic wires as the probe read wlan_station_adv's at run time (K115): `rxstat` on
    // its thresholds only, the low at 0.0 and the high the MAC's reception-power threshold of
    // -95 dBm, which the MAC wrote over the document's 3.16e-13 because it found the high
    // threshold enabled (wlan_mac.pr.c:1598-1614); `txstat` on the falling edge only.
    CHECK_FALSE(r.rxstat_a.rising);
    CHECK_FALSE(r.rxstat_a.falling);
    CHECK(r.rxstat_a.low == 0.0);
    CHECK(std::abs(r.rxstat_a.high - 3.1622776601683797e-13) <= 1e-27);  // not 3.16e-13
    CHECK_FALSE(r.txstat_a.rising);
    CHECK(r.txstat_a.falling);
    CHECK_FALSE(r.txstat_a.low_enabled());
    CHECK_FALSE(r.txstat_a.high_enabled());
}

TEST_CASE("without the reference's wlan_txdel the reference MAC's ACK goes out at the channel's rate",
          "[refport][pr][wlan]") {
    // Finding K113, as a test: the kernel's txdel divides by the transmitter channel's 11 Mbit/s,
    // so the same 304-bit ACK is 27.6 us on the air, and the station that waits for it sees it end
    // 276 us early. The capture measures 304 (a.ra_rx busy, 0.0304 = 100 ACKs a second x 304 us).
    DcfScenario sc;
    sc.until_s = 0.205;
    sc.reference_stages = false;
    const Result r = run(sc);
    REQUIRE(r.ok);
    CHECK(r.errors.empty());
    CHECK(std::abs(r.ack_air_s - 304.0 / 11e6) <= 1e-12);
}

// W35: the reference's MAC reads its receiver's busy state out of `rx_end_time`, which nothing but
// the reference's wlan_power stage writes (wlan_power.ps.c:182-189). install_wlan_stages installs
// it; without it the field keeps its initial value and a frame overlapping another is handed to the
// MAC as if the receiver were idle (the double backoff of wlan-pcf-vs-dcf, seed 1415, at 0.294 s).
// b receives only a's data frames, so its last reception ended just before its last delivery.
TEST_CASE("W35: the reference's wlan_power stage keeps the MAC's reception end time", "[refport][pr][wlan][w35]") {
    const DcfScenario sc;
    const Result r = run(sc);
    REQUIRE(r.ok);
    REQUIRE(r.errors.empty());
    REQUIRE_FALSE(r.rcvd_b.empty());
    std::printf("b: rx_end_time %.17g s, last delivery %.17g s\n", r.rx_end_b, r.rcvd_b.back());
    CHECK(r.rx_end_b > r.rcvd_b.back() - 1e-3);
    CHECK(r.rx_end_b <= r.rcvd_b.back());
}

TEST_CASE("the reference's WLAN MAC: one result at every thread count", "[refport][pr][wlan]") {
    for (const bool hcf : {false, true}) {
        DcfScenario sc;
        sc.until_s = 0.505;
        sc.hcf = hcf;
        const Result one = run(sc);
        REQUIRE(one.ok);
        REQUIRE(one.errors.empty());
        REQUIRE(one.child_model_a == (hcf ? "wlan_mac_hcf" : "wlan_mac"));
        REQUIRE(one.rcvd_b.size() == 41);
        for (std::uint32_t threads : {2u, 4u}) {
            sc.threads = threads;
            const Result r = run(sc);
            CHECK(r.errors.empty());
            CHECK(r.events == one.events);
            CHECK(r.rcvd_b == one.rcvd_b);
            CHECK(r.delay_b == one.delay_b);
            CHECK(r.retx_a == one.retx_a);
        }
    }
}

// Run by ctest netlab_refport_refuses_wlan_two_partitions, which expects the process to abort
// naming the model: the reference keeps the BSS mapping and the field indices in file-scope
// variables (ref_state_kinds.tsv), so a WLAN MAC may not run in two partitions (finding K50).
TEST_CASE("the reference's WLAN MAC in two partitions", "[.wlan_two_abort]") {
    DcfScenario sc;
    sc.until_s = 0.205;
    sc.threads = 2;
    sc.partitions = 2;
    (void)run(sc);
    FAIL("the second partition's WLAN MAC was not refused");
}

// wlan_dispatch.pr.c:153-162 creates wlan_mac_hcf when `HCF Parameters` / `Status` is enabled.
// The HCF MAC waits for an ACK from TX_COMPLETE (wlan_mac_hcf.pr.c:510, :12186) and times out at
// EIFS - DIFS = SIFS + the ACK's air time (:12281), so the wait only holds when it starts at the
// END of the transmission: wlan_station_adv.nd.m's `txstat` wire has its rising edge trigger
// disabled (finding K115). With the rising edge on, the HCF times out before every ACK, retries
// six times and delivered 13 of 41 frames in 0.505 s.
TEST_CASE("with HCF enabled the dispatcher creates the reference's wlan_mac_hcf, and it delivers",
          "[refport][pr][wlan]") {
    DcfScenario sc;
    sc.until_s = 0.505;
    sc.hcf = true;
    const Result r = run(sc);
    for (const auto& e : r.errors) WARN(e);
    if (!r.end_message.empty()) WARN("ended: " << r.end_message);
    REQUIRE(r.ok);
    CHECK(r.errors.empty());
    CHECK(r.end_message.empty());
    CHECK(r.child_model_a == "wlan_mac_hcf");
    CHECK(r.sent_a.size() == 41);
    REQUIRE(r.rcvd_b.size() == r.sent_a.size());
    for (std::size_t i = 0; i < r.rcvd_b.size(); ++i) CHECK(r.rcvd_b[i] > r.sent_a[i]);
    // Every frame acknowledged at the first attempt (wlan_mac_hcf.pr.c:7116-7117 writes the
    // retry count when the ACK arrives).
    CHECK(r.retx_a.size() == r.sent_a.size());
    for (const double v : r.retx_a) CHECK(v == 0.0);
}

// Finding W35. The receiver lock of wlan_power.ps.c, which keeps the reception end time the
// reference's MAC reads (wlan_mac.pr.c:4366, :6721) and makes a frame that arrives while the
// receiver is busy noise. The numbers are the overlap that broke wlan-pcf-vs-dcf at seed 1415: a
// first frame from 0.1515249 s to 0.1518049 s and a second one still arriving after it.
TEST_CASE("W35: the reference's receiver lock keeps the latest reception end and makes an overlap noise",
          "[refport][wlan][w35]") {
    NlWlanRxTimes t{0.0, 0.0, 0.0, 0};
    const double thresh = 1e-12;
    int refused = 0;
    // :178 idle, :183 above the threshold: the frame locks the receiver and keeps its status.
    CHECK(nl_wlan_power_lock(&t, thresh, 0.1515249, 1e-9, 0.1518049, 0, 0, &refused) == NL_WLAN_POWER_KEEP);
    CHECK(t.rx_end_time == 0.1518049);
    CHECK(t.wlan_pk_rx_end_time == 0.1518049);
    // :255-259 busy: a second frame is noise, and :299 still moves the end out to its own.
    CHECK(nl_wlan_power_lock(&t, thresh, 0.1516000, 1e-9, 0.1522769, 0, 0, &refused) == NL_WLAN_POWER_NOISE);
    CHECK(t.rx_end_time == 0.1522769);
    // The end of the first frame is not the end of the reception.
    CHECK(t.rx_end_time > 0.1518049);
    // :178 `<=`: a frame arriving exactly at the end finds the receiver idle.
    CHECK(nl_wlan_power_lock(&t, thresh, 0.1522769, 1e-9, 0.1525000, 0, 0, &refused) == NL_WLAN_POWER_KEEP);
    // :183 strict `>`: a frame exactly at the threshold is too weak, and does not move the end.
    CHECK(nl_wlan_power_lock(&t, thresh, 0.2, thresh, 0.3, 0, 0, &refused) == NL_WLAN_POWER_NOISE);
    CHECK(t.rx_end_time == 0.1525000);
    // :194-201 a powerful frame the channel match made noise is promoted, and its Accept field is
    // left to the caller (nl_wlan_power_neighbor_reject, the test below).
    CHECK(nl_wlan_power_lock(&t, thresh, 0.4, 1e-9, 0.5, 1, 0, &refused) == NL_WLAN_POWER_VALID);
    CHECK(refused == NL_WLAN_POWER_REFUSED_ACCEPT_FIELD);
}

// wlan_power.ps.c:199-201 and wlan_ecc.ps.c:59-63: the promoted frame's "Accept" field, written by
// the power stage and read back by the ecc stage, which then rejects the frame, in both WLAN formats.
TEST_CASE("The reference's wlan_power marks a promoted frame as a neighbour BSS's and wlan_ecc rejects it",
          "[refport][wlan][w35][accept]") {
    packet::FormatRegistry reg;
    REQUIRE(refport::register_wlan_formats(reg).has_value());
    packet::PacketIdGenerator ids;
    for (const char* format : {"wlan_mac", "wlan_control"}) {
        INFO(format);
        const auto fmt = reg.find(format);
        REQUIRE(fmt != nullptr);
        packet::Packet pk = packet::Packet::create(ids, SimTime{}, fmt);
        REQUIRE(pk.set_int("Accept", 1).has_value());
        // The wireless module's ecc, standing in: it accepts every frame.
        const netmodel::Stage ecc = refport::wlan_ecc_stage(
            [](netmodel::TransmissionData& td, const netmodel::StageContext&) { td.accept = true; });
        netmodel::TransmissionData td;
        netmodel::StageContext c;
        c.packet = &pk;
        CHECK(nl_wlan_ecc_neighbor_reject(&pk) == 0);
        ecc(td, c);
        CHECK(td.accept);
        nl_wlan_power_neighbor_reject(&pk);
        CHECK(pk.get_int("Accept").value_or(0) == -1);  // WLANC_NEIGHBOR_BSS_PKT_REJECT
        CHECK(nl_wlan_ecc_neighbor_reject(&pk) != 0);
        ecc(td, c);
        CHECK_FALSE(td.accept);
    }
}

TEST_CASE("W62: installing the reference's stages makes the received power leave out channel-match noise",
          "[refport][wlan][w62]") {
    wireless::WirelessShared shared;
    CHECK_FALSE(shared.rx_power_counts_channel_matched());
    REQUIRE(refport::install_wlan_stages(shared).has_value());
    CHECK(shared.rx_power_counts_channel_matched());
}

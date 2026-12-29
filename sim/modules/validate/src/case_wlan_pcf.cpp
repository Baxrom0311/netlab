// PROVENANCE: ours. See case_wlan_pcf.hpp. Every value below is the reference scenario's, from its
// attribute dump (`WLAN/PCF_vs_DCF`, 2026-12-24); the symbols are mapped to the numbers the
// reference's model stores for them, each cited where it is used.
#include "case_wlan_pcf.hpp"

#include <cmath>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <variant>
#include <vector>

#include "netlab/apps/register.hpp"
#include "json_codec.hpp"
#include "netlab/model/model.hpp"
#include "netlab/refport/ref_process.hpp"
#include "netlab/wireless/builder.hpp"
#include "netlab/wireless/device_radio.hpp"

namespace netlab::validate {
namespace {

namespace fs = std::filesystem;

// One node of the dump. Positions are the reference's: degrees, in a subnet whose grid unit is
// degrees (grid unit 5), so x is the longitude and y the latitude (the measured rule recorded at
// op_ima_obj_pos_get, sim/modules/refport/src/opnet_c_shim.cpp).
struct NodeSpec {
    const char* name;
    std::int64_t address;        // `Wireless LAN MAC Address`
    std::int64_t destination;    // `Destination Address`; -2 is "Random" (oms_auto_addr_support.h:29)
    double lon, lat;
    bool access_point;
    bool pcf;                    // `PCF Parameters` / `PCF Functionality` "Enabled"
    double cfp_interval;         // `PCF Parameters` / `CFP Interval`
    // `Traffic Generation Parameters`: the AP's differs from the stations'.
    const char* on_time;
    const char* off_time;
    const char* interarrival;
};

// The dump's order of the nine nodes.
constexpr NodeSpec kNodes[] = {
    {"PCF_wkstn 1", 1, 2, -58.978076, 10.440825, false, true, 0.018, "constant (40)", "constant (0)", "exponential (0.020)"},
    {"PCF_wkstn 6", 6, 5, -58.977797, 10.440963, false, true, 0.018, "constant (40)", "constant (0)", "exponential (0.020)"},
    {"DCF_wkstn 3", 3, 4, -58.977383, 10.440445, false, false, 0.01, "constant (40)", "constant (0)", "exponential (0.020)"},
    {"AP", 0, -2, -58.977414, 10.440718, true, true, 0.01, "exponential (40)", "exponential (0)", "constant (0.02)"},
    {"PCF_wkstn 2", 2, 1, -58.977755, 10.440654, false, true, 0.018, "constant (40)", "constant (0)", "exponential (0.020)"},
    {"DCF_wkstn 4", 4, 3, -58.977513, 10.440989, false, false, 0.01, "constant (40)", "constant (0)", "exponential (0.020)"},
    {"PCF_wkstn 5", 5, 6, -58.977823, 10.440355, false, true, 0.01, "constant (40)", "constant (0)", "exponential (0.020)"},
    {"PCF_wkstn 7", 7, 8, -58.978073, 10.440561, false, true, 0.018, "constant (40)", "constant (0)", "exponential (0.020)"},
    {"PCF_wkstn 8", 8, 7, -58.97761, 10.44037, false, true, 0.018, "constant (40)", "constant (0)", "exponential (0.020)"},
};

// The reference places a node on a sphere of radius 6378137 m (VOSC_EARTH_RADIUS_METERS, vos.h:339;
// measured, see op_ima_obj_pos_get) and its propagation delay is the straight-line distance between
// two such points. Our medium's positions are metres in a flat frame, so each node is put at its
// east, north and up offsets from the AP in the AP's local tangent frame: a rotation and a
// translation of the geocentric points, which keep every distance the reference measures.
wireless::Position local_position(const NodeSpec& n, const NodeSpec& origin) {
    constexpr double R = 6378137.0;
    constexpr double deg = 3.14159265358979323846 / 180.0;
    auto geo = [&](const NodeSpec& s, double& x, double& y, double& z) {
        x = R * std::cos(s.lat * deg) * std::cos(s.lon * deg);
        y = R * std::cos(s.lat * deg) * std::sin(s.lon * deg);
        z = R * std::sin(s.lat * deg);
    };
    double x, y, z, x0, y0, z0;
    geo(n, x, y, z);
    geo(origin, x0, y0, z0);
    const double dx = x - x0, dy = y - y0, dz = z - z0;
    const double la = origin.lat * deg, lo = origin.lon * deg;
    const double east = -std::sin(lo) * dx + std::cos(lo) * dy;
    const double north = -std::sin(la) * std::cos(lo) * dx - std::sin(la) * std::sin(lo) * dy + std::cos(la) * dz;
    const double up = std::cos(la) * std::cos(lo) * dx + std::cos(la) * std::sin(lo) * dy + std::sin(la) * dz;
    return wireless::Position{east, north, up};
}

Result<model::Model> load_wlan_family() {
    const fs::path p = fs::path(NETLAB_VALIDATE_DEVICE_LIB_DIR) / "wireless_lan.json";
    std::ifstream in(p, std::ios::binary);
    if (!in.good()) return fail(Errc::Io, "cannot read the WLAN device documents " + p.string());
    std::ostringstream ss;
    ss << in.rdbuf();
    auto m = model::json::from_json(ss.str());
    if (!m) return fail(Errc::Parse, "the WLAN device documents do not parse: " + p.string());
    return std::move(*m);
}

// The first row of compound `name` of `obj`.
Result<process::ObjId> row_of(process::Network& net, process::ObjId obj, const char* name) {
    const auto c = net.attr(obj, name);
    if (!c || !std::holds_alternative<process::ObjId>(*c))
        return fail(Errc::Run, std::string("the WLAN MAC has no compound '") + name + "'");
    const auto& rows = net.object(std::get<process::ObjId>(*c)).children;
    if (rows.empty()) return fail(Errc::Run, std::string("the WLAN MAC's compound '") + name + "' has no row");
    return rows.front();
}

Result<void> set_field(process::Network& net, process::ObjId row, const char* name, process::AttrValue v) {
    if (!net.attr(row, name)) return fail(Errc::Run, std::string("the WLAN MAC has no field '") + name + "'");
    net.set_attr(row, name, std::move(v));
    return {};
}

}  // namespace

Result<std::vector<WlanPcfNode>> build_wlan_pcf_vs_dcf(process::Network& net, wireless::WirelessShared& shared) {
    // The reference's WLAN txdel and ber: its MAC states a control frame's rate only in the frame's
    // `Tx Data Rate` field (finding K113), as for wlan-dcf-two-station-refmac.
    if (auto r = shared.pipeline().replace(wireless::StageId::TxDel, refport::wlan_txdel_stage()); !r)
        return fail(Errc::Run, "installing the reference's wlan_txdel failed: " + r.error());
    if (auto r = shared.pipeline().replace(wireless::StageId::Ber, refport::wlan_ber_stage()); !r)
        return fail(Errc::Run, "installing the reference's wlan_ber failed: " + r.error());
    // And its wlan_power's receiver lock (finding W35): the reference's MAC reads its receiver's
    // reception end time out of the state that stage keeps, and without it a frame overlapping
    // another was handed to the MAC as well, which double-scheduled a backoff at seed 1415.
    if (auto r = shared.pipeline().replace(
            wireless::StageId::Power,
            refport::wlan_power_stage(shared, shared.pipeline().stage(wireless::StageId::Power)));
        !r)
        return fail(Errc::Run, "installing the reference's wlan_power failed: " + r.error());
    // The reference's formats and models first: wireless and the standard models register theirs
    // only where the name is free, and the reference's `sink` must be the one that runs.
    if (auto r = refport::register_wlan_formats(net.formats()); !r)
        return fail(Errc::Run, "registering the reference's WLAN formats failed: " + r.error().message);
    if (auto r = refport::register_ref_models(net.models()); !r)
        return fail(Errc::Run, "registering the reference's process models failed");
    wireless::register_models(net);
    apps::register_models(net, nullptr);  // bursty_source
    // The four the capture ran with (the case notes, section 2). "Periodic" is -1
    // (wlan_support.h:184); the connectivity check interval is read as a double (wlan_mac.pr.c:8873).
    net.set_sim_attr("WLAN Beacon Transmission Count", process::AttrValue{std::int64_t{-1}});
    net.set_sim_attr("Closure Method (non-TMM)", process::AttrValue{std::string("No Occlusion")});
    net.set_sim_attr("WLAN Transmission Candidacy", process::AttrValue{std::string("Objects Across Entire Network")});
    net.set_sim_attr("WLAN AP Connectivity Check Interval", process::AttrValue{10.0});

    auto fam = load_wlan_family();
    if (!fam) return std::unexpected(fam.error());
    const model::NodeModel* nm = nullptr;
    for (const auto& m : fam->node_models)
        if (m.name == "wlan_station_adv") nm = &m;
    if (nm == nullptr) return fail(Errc::NotFound, "the WLAN device documents hold no wlan_station_adv");

    auto medium = wireless::add_radio_medium(net, shared);
    if (!medium) return fail(Errc::Run, "adding the radio medium failed: " + medium.error());
    const auto* decl = net.models().declarer("wlan_dispatch");
    if (decl == nullptr) return fail(Errc::Run, "wlan_dispatch has no attribute declarer");

    const NodeSpec& ap = kNodes[3];
    std::vector<WlanPcfNode> out;
    for (const NodeSpec& n : kNodes) {
        auto dev = model::instantiate_device(net, *nm, n.name);
        if (!dev) return fail(Errc::Run, std::string("instantiating ") + n.name + " failed");
        // The radio: frequency hopping at 2 Mbit/s, 0.005 W, -95 dBm (the dump's `Wireless LAN
        // Parameters`). The MAC reads the same from its own compound below.
        wireless::StationOptions ro;
        ro.phy = wireless::PhyType::Fhss;
        ro.data_rate_bps = 2e6;
        ro.transmit_power_w = 0.005;
        ro.rx_power_threshold_dbm = -95.0;
        ro.position = local_position(n, ap);
        auto port = wireless::attach_to_radio_medium(net, shared, *medium, *nm, *dev, "wlan_port_tx0",
                                                     "wlan_port_rx0", ro);
        if (!port) return fail(Errc::Run, std::string("attaching ") + n.name + " to the medium failed: " + port.error());

        const process::ObjId mac = dev->module("wireless_lan_mac");
        net.set_attr(mac, "Address", process::AttrValue{n.address});
        if (auto r = (*decl)(net, mac); !r) return fail(Errc::Run, std::string("declaring ") + n.name + "'s MAC failed");
        auto p = row_of(net, mac, "Wireless LAN Parameters");
        if (!p) return std::unexpected(p.error());
        // Symbol values of wlan_dispatch.pr.m: "Enabled" 1; "Frequency Hopping" 0
        // (WlanC_Frequency_Hopping, wlan_support.h:276); "2 Mbps" 2e6. Fragmentation threshold and
        // buffer size are plain numbers in the dump. Every other field is at the declared default,
        // which is the dump's value (ref_prm_defaults.inc, wlan_dispatch).
        for (auto [field, v] : {std::pair<const char*, process::AttrValue>{"Access Point Functionality",
                                                                            std::int64_t{n.access_point ? 1 : 0}},
                                {"Physical Characteristics", std::int64_t{0}},
                                {"Data Rate", 2e6},
                                {"Fragmentation Threshold", std::int64_t{2304}},
                                {"Buffer Size", std::int64_t{2024000}}})
            if (auto r = set_field(net, *p, field, v); !r) return std::unexpected(r.error());
        if (n.pcf) {
            auto pcf = row_of(net, *p, "PCF Parameters");
            if (!pcf) return std::unexpected(pcf.error());
            if (auto r = set_field(net, *pcf, "PCF Functionality", std::int64_t{1}); !r) return std::unexpected(r.error());
            if (auto r = set_field(net, *pcf, "CFP Interval", n.cfp_interval); !r) return std::unexpected(r.error());
        }
        net.set_attr(dev->module("wlan_mac_intf"), "Destination Address", process::AttrValue{n.destination});
        // `Traffic Generation Parameters`: on from 0.02 s, exponential(92)-byte packets.
        const process::ObjId src = dev->module("source");
        net.set_attr(src, "Start Time", process::AttrValue{std::string("constant (0.02)")});
        net.set_attr(src, "ON State Time", process::AttrValue{std::string(n.on_time)});
        net.set_attr(src, "OFF State Time", process::AttrValue{std::string(n.off_time)});
        net.set_attr(src, "Interarrival Time", process::AttrValue{std::string(n.interarrival)});
        net.set_attr(src, "Packet Size", process::AttrValue{std::string("exponential (92)")});
        out.push_back(WlanPcfNode{n.name, std::move(*dev)});
    }
    return out;
}

Result<RunOutcome> run_wlan_pcf_vs_dcf(const RunRequest& rq) {
    const ValidationCase& c = *rq.kase;
    wireless::WirelessShared shared;
    process::Network net({.seed = rq.seed, .partitions = rq.partitions == 0 ? 1u : rq.partitions,
                          .threads = rq.threads});
    auto nodes = build_wlan_pcf_vs_dcf(net, shared);
    if (!nodes) return std::unexpected(nodes.error());
    if (auto r = net.run_until(SimTime::from_seconds(c.duration_s)); !r)
        return fail(Errc::Run, "the wlan-pcf-vs-dcf run was refused by the engine");
    const auto errors = net.errors();
    if (!errors.empty()) return fail(Errc::Run, "the wlan-pcf-vs-dcf run reported an error: " + errors.front().message);
    // The reference's MAC ends a run it cannot continue with op_sim_end and no error, and so does a
    // distribution that cannot be loaded (finding W34): a run that stopped early measured something else.
    if (net.sim_ended() && net.end_time() < SimTime::from_seconds(c.duration_s))
        return fail(Errc::Run, "the wlan-pcf-vs-dcf run ended at " + std::to_string(net.end_time().seconds()) +
                                   " s: " + net.end_message());
    auto w = make_run_writer(rq);
    if (!w) return std::unexpected(w.error());
    if (auto r = net.write_results(*w); !r) return fail(Errc::Io, "writing results failed: " + r.error().message);
    if (auto r = w->close(); !r) return fail(Errc::Io, "closing the run directory failed: " + r.error().message);
    RunOutcome out;
    out.seed = rq.seed;
    out.dir = rq.out_dir;
    out.events = net.sim().events_executed();
    // Every radio and the medium share one partition (sim/modules/wireless/include/netlab/wireless/medium.hpp,
    // WirelessShared), so the model occupies exactly one.
    out.partitions = 1;
    out.threads = rq.threads == 0 ? 1u : rq.threads;
    return out;
}

namespace {
StatTarget pcf_stat(std::string owner, std::string name, Reduction red, std::string title, std::string unit,
                    double relative_band, std::string opnet_pattern) {
    StatTarget t;
    t.key = StatKey{std::move(owner), std::move(name), red};
    t.title = std::move(title);
    t.unit = std::move(unit);
    t.band = EquivalenceBand{.absolute = 0.0, .relative = relative_band};
    t.opnet_pattern = std::move(opnet_pattern);
    // Every one of the 21: exponential arrivals and sizes into one contended medium. The offered
    // load's EXPECTATION has a closed form; a run's value does not, and an expectation is not
    // shipped as a reference number (sim/docs/validation.md section 3). analytic.ref says the same.
    t.no_closed_form = true;
    t.comment = "No closed form: exponential arrivals and sizes, and contention for the medium; the "
                "reference is the twenty captured runs.";
    return t;
}
}  // namespace

ValidationCase wlan_pcf_vs_dcf() {
    ValidationCase c;
    c.id = "wlan-pcf-vs-dcf";
    c.title = "One BSS, six polled stations and two contending: the reference's PCF_vs_DCF";
    c.description =
        "The reference's own example network WLAN/PCF_vs_DCF, unchanged: an access point, six "
        "stations with the point coordination function enabled and two without, frequency hopping "
        "at 2 Mbit/s, every node sending exponential(92)-byte packets from 0.02 s, the stations "
        "every exponential(0.020) s and the access point every 0.02 s. On our side the nine nodes are the device library's wlan_station_adv, whose "
        "MAC is the reference's own wlan_dispatch, wlan_mac and wlan_mac_interface (refport), over "
        "this product's radio medium with the reference's wlan_txdel, wlan_ber and wlan_power "
        "stages. The reference side is twenty runs of the reference simulator, captured 2026-12-24.";
    c.model.kind = ModelKind::Builtin;
    c.model.builder = "wlan-pcf-vs-dcf";
    // The first twenty four-digit blocks of the decimals of pi, declared before the capture
    // (sim/validation/cases/wlan-pcf-vs-dcf.md, section 2).
    c.seeds = {1415, 9265, 3589, 7932, 3846, 2643, 3832, 7950, 2884, 1971,
               6939, 9375, 1058, 2097, 4944, 5923, 781,  6406, 2862, 899};
    c.warmup_s = 10.0;
    c.duration_s = 60.0;
    c.partitions = 1;
    c.threads = 1;
    c.opnet_scenario = "NLVC5";
    c.opnet_probe = "NLVC5";
    c.opnet_record_gstats = false;
    c.opnet_sim_attrs = {{"WLAN Beacon Transmission Count", "Periodic"},
                         {"Closure Method (non-TMM)", "No Occlusion"},
                         {"WLAN Transmission Candidacy", "Objects Across Entire Network"},
                         {"WLAN AP Connectivity Check Interval", "10"}};
    c.opnet_note =
        "Captured 2026-12-24 from NLVC5, a private copy of the installed WLAN/PCF_vs_DCF whose nodes "
        "run private copies of the WLAN process models, with the scenario's own 28 probes set to "
        "capture mode normal; the 21 vectors of each run exported with op_cvov -vector_data at 17 "
        "digits (the case notes, section 3). The capture is kept outside this repository.";

    // The bands, by the rule declared before the capture (the case notes, section 2): four standard
    // errors of the difference of the two twenty-run means, each side's per-run sample standard
    // deviation over sqrt(20), added in quadrature, rounded UP to one significant figure, relative
    // to the reference's mean. MEASURED 2026-12-30: ours by the twenty per-seed tests of this case
    // built at 7bfac881 (GCC 15.2 Debug, ASan and UBSan), the reference's from the staged capture
    // of 2026-12-24 through parse-export; both reduced by the harness. 4 SE in percent before the
    // rounding is the comment on each line. A band is never loosened afterwards.
    const std::string G = "(global)";
    c.stats = {
        pcf_stat(G, "Wireless LAN.Load (bits/sec)", Reduction::SumPerTime, "global: load", "bit/s", 0.02,  // 1.19
                 "Wireless LAN.Load (bits/sec)"),
        pcf_stat(G, "Wireless LAN.Throughput (bits/sec)", Reduction::SumPerTime, "global: throughput", "bit/s",
                 0.02,  // 1.19
                 "Wireless LAN.Throughput (bits/sec)"),
        pcf_stat(G, "Wireless LAN.Delay (sec)", Reduction::Mean, "global: delay, mean", "s", 0.2,  // 12.07
                 "Wireless LAN.Delay (sec)"),
        pcf_stat(G, "Wireless LAN.Media Access Delay (sec)", Reduction::Mean, "global: media access delay, mean", "s",
                 0.2,  // 12.89
                 "Wireless LAN.Media Access Delay (sec)"),
    };
    struct NodeBands {
        const char* node;
        double delay;  // 0 for the access point, which records none: nothing is addressed to it
        double mad;
    };
    for (const NodeBands& b : {NodeBands{"PCF_wkstn 1", 0.05, 0.04},   // 4.19, 3.33
                               NodeBands{"PCF_wkstn 2", 0.05, 0.04},   // 4.45, 3.99
                               NodeBands{"DCF_wkstn 3", 0.3, 0.2},     // 21.59, 12.66
                               NodeBands{"DCF_wkstn 4", 0.3, 0.2},     // 21.86, 13.61
                               NodeBands{"PCF_wkstn 5", 0.04, 0.04},   // 3.68, 3.59
                               NodeBands{"PCF_wkstn 6", 0.05, 0.05},   // 4.03, 4.72
                               NodeBands{"PCF_wkstn 7", 0.06, 0.07},   // 5.05, 6.74
                               NodeBands{"PCF_wkstn 8", 0.2, 0.09},    // 14.19, 8.10
                               NodeBands{"AP", 0.0, 0.2}}) {           // -, 15.39
        const std::string node = b.node;
        const std::string owner = node + ".wireless_lan_mac";
        const std::string probe = "Independent BSS." + node + ".Wireless Lan.";
        if (b.delay > 0)
            c.stats.push_back(pcf_stat(owner, "Wireless Lan.Delay (sec)", Reduction::Mean, node + ": delay, mean", "s",
                                       b.delay, probe + "Delay (sec)"));
        c.stats.push_back(pcf_stat(owner, "Wireless Lan.Media Access Delay (sec)", Reduction::Mean,
                                   node + ": media access delay, mean", "s", b.mad, probe + "Media Access Delay (sec)"));
    }
    return c;
}

}  // namespace netlab::validate

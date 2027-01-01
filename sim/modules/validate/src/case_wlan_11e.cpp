// PROVENANCE: ours. See case_wlan_11e.hpp. Every value below is the reference scenario's, decoded
// from example_networks/WLAN-11e_study.nt.m and .seq; each symbol is mapped to the number the
// reference's model stores for it, cited where it is used.
#include "case_wlan_11e.hpp"

#include <cstdint>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

#include "json_codec.hpp"
#include "netlab/apps/register.hpp"
#include "netlab/model/model.hpp"
#include "netlab/netmodel/geometry.hpp"
#include "netlab/refport/ref_process.hpp"
#include "netlab/wireless/builder.hpp"
#include "netlab/wireless/device_radio.hpp"

namespace netlab::validate {
namespace {

namespace fs = std::filesystem;

// Which `HCF Parameters` the node carries.
enum class Hcf {
    NotSupported,  // "Not Supported": the declared default row (Status 0)
    Default,       // "Default": the station's; Status "Supported"
    DefaultQap,    // "Default (QAP)"
    Reversed,      // set field by field in the file: kReversedHcf below
};

// One node of the file. Positions are metres in the scenario's subnet `WLAN Network`; the trajectory
// file the eight stations name is in metres as well (WLAN-11e_study.trj: `Position_Unit: Meters`).
struct NodeSpec {
    const char* name;
    std::int64_t address;        // `Wireless LAN MAC Address`
    std::int64_t destination;    // `Destination Address`; -2 is "Random" (oms_auto_addr_support.h:29)
    double x, y;
    std::int64_t bss;            // `Wireless LAN Parameters` / `BSS Identifier`
    bool access_point;
    Hcf hcf;
    std::int64_t tos;            // `Traffic Type of Service`: its integer, e.g. 6 "Interactive Voice (6)"
    double beacon_interval;      // `AP Beacon Interval`; 0.02 is the declared default
};

// The file's order of the eleven nodes. The three access points send nothing (`Traffic Generation
// Parameters` "None"); every station sends to its pair.
constexpr NodeSpec kNodes[] = {
    {"QAP with Reversed AC Config", 13, -2, 33200.0, 21000.0, 3, true, Hcf::Reversed, 0, 0.015},
    {"QAP with Default AC Config", 12, -2, 31600.0, 21000.0, 2, true, Hcf::DefaultQap, 0, 0.02},
    {"nQAP", 11, -2, 30000.0, 21000.0, 1, true, Hcf::NotSupported, 0, 0.02},
    {"Voice-1", 7, 8, 29722.000000000004, 20606.0, 1, false, Hcf::Default, 6, 0.02},
    {"Voice-2", 8, 7, 29920.0, 20701.0, 1, false, Hcf::Default, 6, 0.02},
    {"Video-1", 5, 6, 29908.0, 20346.0, 1, false, Hcf::Default, 5, 0.02},
    {"Video-2", 6, 5, 29672.000000000004, 20775.0, 1, false, Hcf::Default, 5, 0.02},
    {"Background-1", 1, 2, 30055.0, 20369.0, 1, false, Hcf::Default, 1, 0.02},
    {"Best Effort-1", 3, 4, 30151.0, 20527.0, 1, false, Hcf::Default, 0, 0.02},
    {"Best Effort-2", 4, 3, 30094.0, 20915.0, 1, false, Hcf::Default, 0, 0.02},
    {"Background-2", 2, 1, 29845.999999999996, 20482.0, 1, false, Hcf::Default, 1, 0.02},
};

// A field of the `HCF Parameters` row, by its path through the first row of each compound.
struct HcfField {
    const char* path;
    std::int64_t value;
};

// "Default" and "Default (QAP)" as wlan_dispatch.pr.m's symbol map of `HCF Parameters` gives them,
// less what they share with the declared default row (ref_prm_defaults.inc, wlan_dispatch).
constexpr HcfField kDefaultHcf[] = {{"Status", 1}};
constexpr HcfField kDefaultQapHcf[] = {
    {"Status", 1},
    {"EDCA Parameters/Access Category Parameters/Voice/AIFSN", 1},
    {"EDCA Parameters/Access Category Parameters/Video/AIFSN", 1},
    {"EDCA Parameters/Access Category Parameters/Best Effort/CWmax", -2},
};

// The access point of BSS 3, as the file sets it, in the file's order: its own EDCA parameters with
// the categories' priorities reversed, and the set it advertises.
constexpr HcfField kReversedHcf[] = {
    {"Status", 1},
    {"EDCA Parameters/Access Category Parameters/Video/CWmin", 15},
    {"EDCA Parameters/Access Category Parameters/Video/CWmax", 63},
    {"EDCA Parameters/Access Category Parameters/Video/AIFSN", 3},
    {"EDCA Parameters/Access Category Parameters/Video/TXOP Limits/DS-CCK", 6016},
    {"EDCA Parameters/Access Category Parameters/Video/TXOP Limits/Extended Rate and OFDM", 0},
    {"EDCA Parameters/Access Category Parameters/Video/TXOP Limits/FHSS and IR", 0},
    {"EDCA Parameters/Access Category Parameters/Best Effort/CWmin", 7},
    {"EDCA Parameters/Access Category Parameters/Best Effort/CWmax", 15},
    {"EDCA Parameters/Access Category Parameters/Best Effort/AIFSN", 1},
    {"EDCA Parameters/Access Category Parameters/Best Effort/TXOP Limits/DS-CCK", 0},
    {"EDCA Parameters/Access Category Parameters/Best Effort/TXOP Limits/Extended Rate and OFDM", 3008},
    {"EDCA Parameters/Access Category Parameters/Best Effort/TXOP Limits/FHSS and IR", 0},
    {"EDCA Parameters/Access Category Parameters/Background/CWmin", 3},
    {"EDCA Parameters/Access Category Parameters/Background/CWmax", 7},
    {"EDCA Parameters/Access Category Parameters/Background/AIFSN", 1},
    {"EDCA Parameters/Access Category Parameters/Background/TXOP Limits/DS-CCK", 0},
    {"EDCA Parameters/Access Category Parameters/Background/TXOP Limits/Extended Rate and OFDM", 1504},
    {"EDCA Parameters/Access Category Parameters/Background/TXOP Limits/FHSS and IR", 0},
    {"EDCA Parameters/Access Category Parameters/Voice/CWmin", 15},
    {"EDCA Parameters/Access Category Parameters/Voice/CWmax", 1023},
    {"EDCA Parameters/Access Category Parameters/Voice/AIFSN", 7},
    {"EDCA Parameters/Access Category Parameters/Voice/TXOP Limits/DS-CCK", 3264},
    {"EDCA Parameters/Access Category Parameters/Voice/TXOP Limits/Extended Rate and OFDM", 0},
    {"EDCA Parameters/Access Category Parameters/Voice/TXOP Limits/FHSS and IR", 0},
    {"AP Specific Parameters/Parameters Advertised in BSS/EDCA Parameter Set Distribution", 1},
    {"AP Specific Parameters/Parameters Advertised in BSS/EDCA Parameter Set/Video/CWmin", 15},
    {"AP Specific Parameters/Parameters Advertised in BSS/EDCA Parameter Set/Video/CWmax", 1023},
    {"AP Specific Parameters/Parameters Advertised in BSS/EDCA Parameter Set/Video/AIFSN", 3},
    {"AP Specific Parameters/Parameters Advertised in BSS/EDCA Parameter Set/Video/TXOP Limits/DS-CCK", 6016},
    {"AP Specific Parameters/Parameters Advertised in BSS/EDCA Parameter Set/Video/TXOP Limits/Extended Rate and OFDM", 0},
    {"AP Specific Parameters/Parameters Advertised in BSS/EDCA Parameter Set/Video/TXOP Limits/FHSS and IR", 0},
    {"AP Specific Parameters/Parameters Advertised in BSS/EDCA Parameter Set/Best Effort/CWmin", 7},
    {"AP Specific Parameters/Parameters Advertised in BSS/EDCA Parameter Set/Best Effort/CWmax", 15},
    {"AP Specific Parameters/Parameters Advertised in BSS/EDCA Parameter Set/Best Effort/AIFSN", 2},
    {"AP Specific Parameters/Parameters Advertised in BSS/EDCA Parameter Set/Best Effort/TXOP Limits/DS-CCK", 0},
    {"AP Specific Parameters/Parameters Advertised in BSS/EDCA Parameter Set/Best Effort/TXOP Limits/Extended Rate and OFDM", 3008},
    {"AP Specific Parameters/Parameters Advertised in BSS/EDCA Parameter Set/Best Effort/TXOP Limits/FHSS and IR", 0},
    {"AP Specific Parameters/Parameters Advertised in BSS/EDCA Parameter Set/Background/CWmin", 3},
    {"AP Specific Parameters/Parameters Advertised in BSS/EDCA Parameter Set/Background/CWmax", 7},
    {"AP Specific Parameters/Parameters Advertised in BSS/EDCA Parameter Set/Background/AIFSN", 2},
    {"AP Specific Parameters/Parameters Advertised in BSS/EDCA Parameter Set/Background/TXOP Limits/DS-CCK", 0},
    {"AP Specific Parameters/Parameters Advertised in BSS/EDCA Parameter Set/Background/TXOP Limits/Extended Rate and OFDM", 1504},
    {"AP Specific Parameters/Parameters Advertised in BSS/EDCA Parameter Set/Background/TXOP Limits/FHSS and IR", 0},
    {"AP Specific Parameters/Parameters Advertised in BSS/EDCA Parameter Set/Voice/CWmin", 15},
    {"AP Specific Parameters/Parameters Advertised in BSS/EDCA Parameter Set/Voice/CWmax", 1023},
    {"AP Specific Parameters/Parameters Advertised in BSS/EDCA Parameter Set/Voice/AIFSN", 7},
    {"AP Specific Parameters/Parameters Advertised in BSS/EDCA Parameter Set/Voice/TXOP Limits/DS-CCK", 3264},
    {"AP Specific Parameters/Parameters Advertised in BSS/EDCA Parameter Set/Voice/TXOP Limits/Extended Rate and OFDM", 0},
    {"AP Specific Parameters/Parameters Advertised in BSS/EDCA Parameter Set/Voice/TXOP Limits/FHSS and IR", 0},
};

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
Result<process::ObjId> row_of(process::Network& net, process::ObjId obj, std::string_view name) {
    const auto c = net.attr(obj, std::string(name));
    if (!c || !std::holds_alternative<process::ObjId>(*c))
        return fail(Errc::Run, "the WLAN MAC has no compound '" + std::string(name) + "'");
    const auto& rows = net.object(std::get<process::ObjId>(*c)).children;
    if (rows.empty()) return fail(Errc::Run, "the WLAN MAC's compound '" + std::string(name) + "' has no row");
    return rows.front();
}

Result<void> set_field(process::Network& net, process::ObjId row, std::string_view name, process::AttrValue v) {
    if (!net.attr(row, std::string(name))) return fail(Errc::Run, "the WLAN MAC has no field '" + std::string(name) + "'");
    net.set_attr(row, std::string(name), std::move(v));
    return {};
}

// Sets `f.path` under `row`: every segment but the last names a compound, of which the first row is
// taken.
Result<void> set_path(process::Network& net, process::ObjId row, const HcfField& f) {
    std::string_view rest = f.path;
    for (auto slash = rest.find('/'); slash != std::string_view::npos; slash = rest.find('/')) {
        auto next = row_of(net, row, rest.substr(0, slash));
        if (!next) return std::unexpected(next.error());
        row = *next;
        rest.remove_prefix(slash + 1);
    }
    return set_field(net, row, rest, process::AttrValue{f.value});
}

// The channel an access point or station on BSS `bss` uses when `Channel Settings` is "Auto
// Assigned" and the BSS identifier is set explicitly: wlan_mac_hcf.pr.c:1996-2006 takes the BSS
// identifier as the index and the channel as (5 * index) % 11 + 1 (WLANC_CH_STEP_FOR_NO_OVERLAP 5,
// WLANC_CHANNEL_COUNT 11, wlan_support.h). The MAC then writes that channel's band into its own
// transmitter and receiver (:2067-2071); the radio is given the same channel here.
int auto_channel(std::int64_t bss) { return static_cast<int>((5 * bss) % 11 + 1); }

constexpr double kCornerLat = 24.87070640176599 + 0.4961147902869619 / 2.0;
constexpr double kCornerLon = -53.21227373068434 - 0.679249448123602 / 2.0;

// The stations' trajectory, WLAN-11e_study.trj, relative to each station's own position: three
// minutes where it stands, two to move 1600 m east, two more waiting there, two to move 1600 m more.
Result<netmodel::Trajectory> trajectory_from(const netmodel::Position& p0) {
    const auto at = [&](double dx) { return netmodel::Position{p0.x + dx, p0.y, p0.altitude}; };
    auto t = netmodel::Trajectory::make({
        {SimTime::from_seconds(180.0), at(0.0)},
        {SimTime::from_seconds(300.0), at(1600.0)},
        {SimTime::from_seconds(420.0), at(1600.0)},
        {SimTime::from_seconds(540.0), at(3200.0)},
    });
    if (!t) return fail(Errc::Run, "the stations' trajectory is refused: " + t.error());
    return std::move(*t);
}

}  // namespace

Result<std::vector<Wlan11eNode>> build_wlan_11e_study(process::Network& net, wireless::WirelessShared& shared) {
    // The reference's txdel, ber and power stages: what every medium a reference WLAN MAC runs on
    // needs (findings K113 and W35).
    if (auto r = refport::install_wlan_stages(shared); !r) return fail(Errc::Run, r.error());
    // The reference's formats and models first: wireless and the standard models register theirs
    // only where the name is free, and the reference's `sink` must be the one that runs.
    if (auto r = refport::register_wlan_formats(net.formats()); !r)
        return fail(Errc::Run, "registering the reference's WLAN formats failed: " + r.error().message);
    if (auto r = refport::register_ref_models(net.models()); !r)
        return fail(Errc::Run, "registering the reference's process models failed");
    wireless::register_models(net);
    apps::register_models(net, nullptr);  // bursty_source
    // The scenario's simulation attributes (WLAN-11e_study.seq). "Periodic" is -1 (wlan_support.h:184);
    // the connectivity check interval is read as a double (wlan_mac_hcf.pr.c reads it as wlan_mac.pr.c:8873 does).
    net.set_sim_attr("WLAN Beacon Transmission Count", process::AttrValue{std::int64_t{-1}});
    net.set_sim_attr("Closure Method (non-TMM)", process::AttrValue{std::string("No Occlusion")});
    net.set_sim_attr("WLAN Transmission Candidacy", process::AttrValue{std::string("Objects Across Entire Network")});
    net.set_sim_attr("WLAN AP Connectivity Check Interval", process::AttrValue{0.5});
    // Where the reference puts the network on the earth (finding W63): WLAN-11e_study.nt.m places its
    // metre subnet `WLAN Network` in the degree world at x position -53.21227373068434, y position
    // 24.87070640176599 (its centre), x span 0.679249448123602 and y span 0.4961147902869619 degrees
    // (read from the file's subnet record, 2026-12-31). Its upper-left corner, by the rule
    // op_ima_obj_pos_get measured (finding K84), is the centre less half the x span and plus half
    // the y span. Every distance of the run is then the reference's geocentric chord.
    net.set_attr(0, netmodel::kCornerLatitudeAttr, process::AttrValue{kCornerLat});
    net.set_attr(0, netmodel::kCornerLongitudeAttr, process::AttrValue{kCornerLon});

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

    std::vector<Wlan11eNode> out;
    for (const NodeSpec& n : kNodes) {
        auto dev = model::instantiate_device(net, *nm, n.name);
        if (!dev) return fail(Errc::Run, std::string("instantiating ") + n.name + " failed");
        // The radio: direct sequence at 5.5 Mbit/s, 0.003 W, the declared -95 dBm threshold. The MAC
        // reads the same from its own compound below.
        wireless::StationOptions ro;
        ro.phy = wireless::PhyType::DsssLong;
        ro.data_rate_bps = 5.5e6;
        ro.transmit_power_w = 0.003;
        ro.rx_power_threshold_dbm = -95.0;
        ro.channel = auto_channel(n.bss);
        ro.position = netmodel::Position{n.x, n.y, 0.0};
        if (!n.access_point) {
            auto t = trajectory_from(ro.position);
            if (!t) return std::unexpected(t.error());
            ro.trajectory = std::move(*t);
        }
        auto port = wireless::attach_to_radio_medium(net, shared, *medium, *nm, *dev, "wlan_port_tx0",
                                                     "wlan_port_rx0", ro);
        if (!port) return fail(Errc::Run, std::string("attaching ") + n.name + " to the medium failed: " + port.error());

        const process::ObjId mac = dev->module("wireless_lan_mac");
        net.set_attr(mac, "Address", process::AttrValue{n.address});
        if (auto r = (*decl)(net, mac); !r) return fail(Errc::Run, std::string("declaring ") + n.name + "'s MAC failed");
        auto p = row_of(net, mac, "Wireless LAN Parameters");
        if (!p) return std::unexpected(p.error());
        // Symbol values of wlan_dispatch.pr.m: "Direct Sequence" 1 (WlanC_Direct_Sequence,
        // wlan_support.h); "5.5 Mbps" 5.5e6; "Enabled" 1. `Rts Threshold` and `Fragmentation
        // Threshold` "None", `Channel Settings` "Auto Assigned" and `PCF Parameters` "Disabled" are
        // the declared defaults (ref_prm_defaults.inc, wlan_dispatch), and so is every field the
        // file does not set.
        for (auto [field, v] : {std::pair<const char*, process::AttrValue>{"Access Point Functionality",
                                                                            std::int64_t{n.access_point ? 1 : 0}},
                                {"Physical Characteristics", std::int64_t{1}},
                                {"Data Rate", 5.5e6},
                                {"BSS Identifier", n.bss},
                                {"Transmit Power", 0.003},
                                {"AP Beacon Interval", n.beacon_interval},
                                // Finding W64: the .nt.m sets 2 024 000 bits on the three access
                                // points only (a big-endian 32-bit value in each of their records);
                                // a station keeps wlan_dispatch.pr.m's default, 256 000. Until
                                // 2027-01-01 every node had 2 024 000, so a station scanning for a
                                // new AP held all the traffic of its scan where the reference's held
                                // about 21 frames.
                                {"Buffer Size", std::int64_t{n.access_point ? 2024000 : 256000}},
                                {"Roaming Capability", std::int64_t{n.access_point ? 0 : 1}}})
            if (auto r = set_field(net, *p, field, v); !r) return std::unexpected(r.error());
        auto hcf = row_of(net, *p, "HCF Parameters");
        if (!hcf) return std::unexpected(hcf.error());
        const auto apply = [&](const auto& fields) -> Result<void> {
            for (const HcfField& f : fields)
                if (auto r = set_path(net, *hcf, f); !r) return r;
            return {};
        };
        Result<void> set{};
        switch (n.hcf) {
            case Hcf::NotSupported: break;
            case Hcf::Default: set = apply(kDefaultHcf); break;
            case Hcf::DefaultQap: set = apply(kDefaultQapHcf); break;
            case Hcf::Reversed: set = apply(kReversedHcf); break;
        }
        if (!set) return std::unexpected(set.error());

        const process::ObjId intf = dev->module("wlan_mac_intf");
        net.set_attr(intf, "Destination Address", process::AttrValue{n.destination});
        net.set_attr(intf, "Type of Service", process::AttrValue{n.tos});
        if (!n.access_point) {
            // `Traffic Generation Parameters`: on from 0.02 s for an hour, 1000 to 2000-byte packets
            // every exponential(0.125) s. The access points keep the node model's "None" (below).
            const process::ObjId src = dev->module("source");
            net.set_attr(src, "Start Time", process::AttrValue{std::string("constant (0.02)")});
            net.set_attr(src, "ON State Time", process::AttrValue{std::string("constant (3600.0)")});
            net.set_attr(src, "OFF State Time", process::AttrValue{std::string("constant (0.0)")});
            net.set_attr(src, "Interarrival Time", process::AttrValue{std::string("exponential (0.125)")});
            net.set_attr(src, "Packet Size", process::AttrValue{std::string("uniform (1000, 2000)")});
        } else {
            // "None" in the reference is a compound with no rows: the source never starts. This
            // product's bursty_source has flat attributes whose defaults generate (Start Time
            // constant (5.0), apps/src/traf_gen.cpp), so the node model's "None" has to be said.
            net.set_attr(dev->module("source"), "Start Time", process::AttrValue{std::string("Never")});
        }
        out.push_back(Wlan11eNode{n.name, std::move(*dev)});
    }
    return out;
}

}  // namespace netlab::validate

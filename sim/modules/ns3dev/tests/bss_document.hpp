#pragma once
// The network document of sim/docs/ns3dev.md, "The test": an IP host, wired to an 802.11ax access
// point, whose one station is the wireless interface of a second IP host. Everything above the
// radio is this product's: ip_traf_gen, ip_encap_v4 and ip_dispatch on both hosts.
//
//   hostA [traf_gen - ip_encap - ip] --1 us--> ap [wlan: ns3_wifi_ax_ap]
//                                               ||  association (two zero-delay streams)
//   hostB [traf_gen - ip_encap - ip - wlan: ns3_wifi_ax_sta]
//
// The traffic is the #297 step-3 gate's (sim/modules/ns3host/tests/scenarios/wifi_he_scenario.hpp):
// 1500-byte MSDUs every 40 us from 0.5 s, so that the radio sees what the gate's packet-socket
// client gave it. An MSDU here is an IP datagram: a 1480-byte payload and IP's 20-byte header.
#include <string>
#include <utility>
#include <vector>

#include "netlab/model/model.hpp"

namespace ns3dev_test {

namespace m = netlab::model;

struct DocParams {
    double distance_m = 5.0;
    double wire_delay_s = 1e-6;
    double first_arrival_s = 0.5;  // at the access point
    double interarrival_s = 40e-6;
    int payload_bytes = 1480;
    double duration_s = 2.0;
    std::string ssid = "netlab-ns3host";  // the gate's: it is in every beacon, so in the trace
    std::string sta_ssid;                 // empty: the access point's
    std::string trace_file;               // the access point's "ns-3 Trace File"
    std::string rate_control = "ns3::IdealWifiManager";
    // false: the receiving host is IP alone, with no traffic generator above it. The reference's
    // ip_traf_gen keeps network-wide state in file-scope variables (finding K50; it reaches
    // oms_dist_support.ex.c's distribution cache), so it runs in one partition only, and a
    // network with two of them can not be spread over partitions. With this the sender's is the
    // only one, and the receiver's IP still counts what it receives.
    bool receiver_traf_gen = true;
};

inline m::Value vs(std::string v) { return m::Value::string(std::move(v)); }
inline m::Value vd(double v) { return m::Value::real(v); }
inline m::Value vi(std::int64_t v) { return m::Value::integer(v); }
inline m::Value vc(std::vector<m::NamedValue> f) { return m::Value::compound(std::move(f)); }
inline m::Value vl(std::vector<m::Value> v) { return m::Value::list(std::move(v)); }

// IP's configuration of a host with one interface, as the document writes it: the compound
// attributes `ip_dispatch` reads (sim/modules/ip/src/config.cpp, read_config).
inline std::vector<m::NamedValue> ip_host_attrs(const std::string& address) {
    return {
        // A host: "Disabled", as the reference's host node models state it. ip_dispatch's own
        // default is the .pr.m's "Enabled" since finding K220 closed, and the document said
        // nothing because it did not need to while the default was 0. First, because a document is
        // written with its attributes sorted by name and test_wifi_ax_doc.cpp compares its round trip whole.
        {"gateway", vi(0)},
        {"ip host parameters",
         vc({{"Interface Information",
             vl({vc({{"Name", vs("IF0")}, {"Address", vs(address)}, {"Subnet Mask", vs("255.255.255.0")}})})}})},
        // Efficiency mode: no forwarding delay in the host (sim/docs/ip.md).
        {"ip processing information", vl({vc({{"Datagram Forwarding Rate", vd(-1.0)}})})},
    };
}

inline m::NodeModel ip_host(std::string name, const std::string& address, std::vector<m::NamedValue> traf_gen_attrs,
                            bool with_station, const DocParams& p, bool upper = true) {
    m::NodeModel nm;
    nm.name = std::move(name);
    if (upper) {
        nm.modules.push_back(m::Module{"traf_gen", m::ModuleKind::Processor, "ip_traf_gen", std::move(traf_gen_attrs)});
        nm.modules.push_back(m::Module{"ip_encap", m::ModuleKind::Processor, "ip_encap_v4", {}});
    }
    nm.modules.push_back(m::Module{"ip", m::ModuleKind::Processor, "ip_dispatch", ip_host_attrs(address)});
    // ppp_ip_station_adv's wiring (sim/modules/model/library/devices/ip.json).
    if (upper) {
        nm.connections.push_back(m::Connection{"ip_to_encap", m::ConnKind::Stream, "ip", 0, "ip_encap", 0, "", ""});
        nm.connections.push_back(m::Connection{"encap_to_ip", m::ConnKind::Stream, "ip_encap", 0, "ip", 0, "", ""});
        nm.connections.push_back(m::Connection{"encap_to_gen", m::ConnKind::Stream, "ip_encap", 1, "traf_gen", 0, "", ""});
        nm.connections.push_back(m::Connection{"gen_to_encap", m::ConnKind::Stream, "traf_gen", 0, "ip_encap", 1, "", ""});
    }
    if (with_station) {
        std::vector<m::NamedValue> sta{{"Position X (m)", vd(p.distance_m)}};
        if (!p.sta_ssid.empty()) sta.push_back({"SSID", vs(p.sta_ssid)});
        else sta.push_back({"SSID", vs(p.ssid)});
        nm.modules.push_back(m::Module{"wlan", m::ModuleKind::Processor, "ns3_wifi_ax_sta", std::move(sta)});
        m::Connection up{"ip_to_wlan", m::ConnKind::Stream, "ip", 1, "wlan", 0, "", ""};
        up.attrs = {{"ip addr index", vi(0)}};
        m::Connection down{"wlan_to_ip", m::ConnKind::Stream, "wlan", 0, "ip", 1, "", ""};
        down.attrs = {{"ip addr index", vi(0)}};
        nm.connections.push_back(std::move(up));
        nm.connections.push_back(std::move(down));
    }
    return nm;
}

inline m::Model bss_document(const DocParams& p) {
    m::Model doc;
    doc.name = "wifi-ax-bss";
    doc.description = "An IP host wired to an ns-3.46 802.11ax access point; its station is a second IP host's "
                      "wireless interface (sim/docs/ns3dev.md)";
    std::vector<m::NamedValue> flows{
        {"Traffic Generation Parameters",
         vl({vc({{"Start Time", vd(p.first_arrival_s - p.wire_delay_s)},
               {"Packet Inter-Arrival Time", vs("constant (" + std::to_string(p.interarrival_s) + ")")},
               {"Packet Size", vs("constant (" + std::to_string(p.payload_bytes) + ")")},
               {"Destination IP Address", vs("10.0.0.2")},
               {"Type of Service", vi(0)}})})}};
    // The process models the modules name: the document declares them, the registry implements them.
    for (const char* pm : {"ip_dispatch", "ip_encap_v4", "ip_traf_gen", "ns3_wifi_ax_ap", "ns3_wifi_ax_sta"})
        doc.process_models.push_back(m::ProcessModel{pm, "", {}, m::Value::compound({}), {}, {}});
    doc.node_models.push_back(ip_host("wired_ip_host", "10.0.0.1", std::move(flows), false, p));
    doc.node_models.push_back(ip_host("wifi_ip_station", "10.0.0.2", {}, true, p, p.receiver_traf_gen));
    m::NodeModel ap;
    ap.name = "wifi_ax_access_point";
    // Attributes in name order, which is the order the file keeps them in.
    std::vector<m::NamedValue> ap_attrs{{"Rate Control", vs(p.rate_control)}, {"SSID", vs(p.ssid)}};
    if (!p.trace_file.empty()) ap_attrs.push_back({"ns-3 Trace File", vs(p.trace_file)});
    ap.modules.push_back(m::Module{"wlan", m::ModuleKind::Processor, "ns3_wifi_ax_ap", std::move(ap_attrs)});
    doc.node_models.push_back(std::move(ap));

    doc.nodes = {m::Node{"hostA", "", "wired_ip_host", 100, 100, {}}, m::Node{"ap", "", "wifi_ax_access_point", 300, 100, {}},
                 m::Node{"hostB", "", "wifi_ip_station", 500, 100, {}}};
    const auto wire = netlab::SimTime::from_seconds(p.wire_delay_s);
    m::Stream a_to_ap{"hostA-ap", "hostA", "ip", 1, "ap", "wlan", 0, wire, false};
    a_to_ap.attrs = {{"ip addr index", vi(0)}};
    m::Stream ap_to_a{"ap-hostA", "ap", "wlan", 0, "hostA", "ip", 1, wire, false};
    ap_to_a.attrs = {{"ip addr index", vi(0)}};
    doc.streams = {std::move(a_to_ap), std::move(ap_to_a),
                   m::Stream{"ap-hostB", "ap", "wlan", 1, "hostB", "wlan", 1, netlab::SimTime{}, false},
                   m::Stream{"hostB-ap", "hostB", "wlan", 1, "ap", "wlan", 1, netlab::SimTime{}, false}};
    m::Scenario sc;
    sc.name = "downlink";
    sc.seed = 1;
    sc.duration = netlab::SimTime::from_seconds(p.duration_s);
    doc.scenarios = {sc};
    return doc;
}

}  // namespace ns3dev_test

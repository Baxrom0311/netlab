#pragma once
// One 802.11ax BSS of ns-3.46 (an access point and its stations), built the way the native oracle
// builds it. Plain ns-3.46 API and the C++ standard library only: the hosted devices
// (src/wifi_ax.cpp) and the native ns-3.46 driver (~/netlab-oracles/ns3/ns3dev-wifi/) include
// this file unchanged, so that both build the same objects in the same order and so draw the same
// random numbers (sim/docs/ns3dev.md, "The native comparison").
//
// The construction order is that of sim/modules/ns3host/tests/scenarios/wifi_he_scenario.hpp, the
// #297 step-3 gate: the access point's node is made first and the stations' after it, the
// stations' devices are installed first, then mobility for the access point and the stations. So
// a BSS of one station configured as that gate is that gate's model, minus its packet sockets.
//
// Provenance: our own code, written against ns-3.46's public API.
#include "ns3/callback.h"
#include "ns3/mobility-helper.h"
#include "ns3/net-device-container.h"
#include "ns3/node-container.h"
#include "ns3/nstime.h"
#include "ns3/packet.h"
#include "ns3/position-allocator.h"
#include "ns3/rng-seed-manager.h"
#include "ns3/simulator.h"
#include "ns3/ssid.h"
#include "ns3/string.h"
#include "ns3/vector.h"
#include "ns3/wifi-helper.h"
#include "ns3/wifi-mac-helper.h"
#include "ns3/wifi-mac.h"
#include "ns3/wifi-mpdu.h"
#include "ns3/wifi-net-device.h"
#include "ns3/wifi-phy.h"
#include "ns3/wifi-remote-station-manager.h"
#include "ns3/wifi-psdu.h"
#include "ns3/wifi-tx-vector.h"
#include "ns3/yans-wifi-helper.h"

#include <cstdint>
#include <cstdio>
#include <functional>
#include <optional>
#include <string>
#include <vector>

namespace ns3dev_bss {

struct Position {
    double x = 0, y = 0, z = 0;
};

struct BssConfig {
    std::uint32_t seed = 1;
    std::uint64_t run = 1;
    std::string ssid = "netlab";
    // ns-3's WifiPhy "ChannelSettings": {number, width MHz, band, primary20 index}.
    std::string channel = "{36, 20, BAND_5GHZ, 0}";
    // One of kRateManagers; DataMode is read by ns3::ConstantRateWifiManager only.
    std::string rate_manager = "ns3::IdealWifiManager";
    std::string data_mode = "HeMcs7";
    Position ap;
    std::vector<Position> stations;
};

// The rate managers a document may name. Others exist in ns-3.46; these are the ones linked
// (sim/third_party/ns3/tools/closure-sources.txt) and tested.
inline const char* const kRateManagers[] = {"ns3::IdealWifiManager", "ns3::ConstantRateWifiManager",
                                            "ns3::MinstrelHtWifiManager"};

// What the receiving device knew of the PPDU that carried an MSDU. Read from traces and queries
// that build nothing: a trace that hands its sink a Packet (MonitorSnifferRx, the state helper's
// RxOk) makes one for A-MPDUs only when a sink is connected, and so moves every later packet uid
// (sim/docs/ns3dev.md, "Observing without changing").
struct RxInfo {
    int mcs = -1;            // HE MCS of the PPDU whose payload the PHY last began to receive; -1: not HE SU
    unsigned width_mhz = 0;  // its channel width
    bool has_rssi = false;   // the station manager's most recent RSSI from the transmitter
    double rssi_dbm = 0;
};

// `who` is 0 for the access point and k (1..N) for station k.
using Deliver = std::function<void(std::size_t who, ns3::Ptr<const ns3::Packet>, std::uint16_t protocol,
                                   const RxInfo&)>;
using Line = std::function<void(const char*)>;

class Bss {
public:
    // Builds the BSS in the world the caller has selected (ns-3's own, natively). `deliver` is
    // called for every MSDU a device hands up; `trace`, if set, receives one line per PSDU put on
    // the air, in the gate's format.
    void Build(const BssConfig& c, Deliver deliver, Line trace) {
        using namespace ns3;
        cfg_ = c;
        deliver_ = std::move(deliver);
        trace_ = std::move(trace);
        RngSeedManager::SetSeed(c.seed);
        RngSeedManager::SetRun(c.run);

        NodeContainer ap, sta;
        ap.Create(1);
        sta.Create(static_cast<std::uint32_t>(c.stations.size()));

        WifiHelper wifi;
        wifi.SetStandard(WIFI_STANDARD_80211ax);
        if (c.rate_manager == "ns3::ConstantRateWifiManager") {
            wifi.SetRemoteStationManager(c.rate_manager, "DataMode", StringValue(c.data_mode), "ControlMode",
                                         StringValue(c.data_mode));
        } else {
            wifi.SetRemoteStationManager(c.rate_manager);
        }
        YansWifiChannelHelper channel = YansWifiChannelHelper::Default();
        YansWifiPhyHelper phy;
        phy.SetChannel(channel.Create());
        phy.Set("ChannelSettings", StringValue(c.channel));

        WifiMacHelper mac;
        Ssid ssid(c.ssid);
        mac.SetType("ns3::StaWifiMac", "Ssid", SsidValue(ssid));
        NetDeviceContainer staDev = wifi.Install(phy, mac, sta);
        mac.SetType("ns3::ApWifiMac", "Ssid", SsidValue(ssid));
        NetDeviceContainer apDev = wifi.Install(phy, mac, ap);

        MobilityHelper mobility;
        Ptr<ListPositionAllocator> pos = CreateObject<ListPositionAllocator>();
        pos->Add(Vector(c.ap.x, c.ap.y, c.ap.z));
        for (const Position& p : c.stations) pos->Add(Vector(p.x, p.y, p.z));
        mobility.SetPositionAllocator(pos);
        mobility.SetMobilityModel("ns3::ConstantPositionMobilityModel");
        mobility.Install(ap);
        mobility.Install(sta);

        dev_.clear();
        dev_.push_back(DynamicCast<WifiNetDevice>(apDev.Get(0)));
        for (std::uint32_t i = 0; i < staDev.GetN(); ++i) dev_.push_back(DynamicCast<WifiNetDevice>(staDev.Get(i)));
        last_.assign(dev_.size(), RxInfo{});
        hooks_.clear();
        hooks_.reserve(dev_.size());
        for (std::size_t w = 0; w < dev_.size(); ++w) hooks_.push_back(Hook{this, w});
        for (Hook& h : hooks_) {
            Ptr<WifiPhy> wphy = dev_[h.who]->GetPhy();
            wphy->TraceConnectWithoutContext("PhyTxPsduBegin", MakeCallback(&Hook::TxPsdu, &h));
            wphy->TraceConnectWithoutContext("PhyRxPayloadBegin", MakeCallback(&Hook::PayloadBegin, &h));
            dev_[h.who]->SetReceiveCallback(MakeCallback(&Hook::Receive, &h));
        }
    }

    std::size_t Devices() const { return dev_.size(); }
    ns3::Ptr<ns3::WifiNetDevice> Device(std::size_t who) const { return dev_[who]; }
    std::uint32_t NodeId(std::size_t who) const { return dev_[who]->GetNode()->GetId(); }
    // Hands an MSDU to `from`'s device for `to`. False if the device refused it (ns-3's own
    // answer: a station that is not associated, for one).
    bool Send(std::size_t from, std::size_t to, ns3::Ptr<ns3::Packet> p, std::uint16_t protocol) {
        return dev_[from]->Send(p, dev_[to]->GetAddress(), protocol);
    }
    // Label of a device in the trace: "ap", and "sta" for a single station (the gate's own
    // spelling) or "sta<k>".
    std::string Label(std::size_t who) const {
        if (who == 0) return "ap";
        if (dev_.size() == 2) return "sta";
        return "sta" + std::to_string(who);
    }
    // HE data PSDUs `who` has put on the air, by MCS (the gate's `data_psdus_by_mcs`).
    const std::vector<std::uint64_t>& DataPsdusByMcs(std::size_t who) const { return hooks_[who].by_mcs; }

private:
    struct Hook {
        Bss* bss;
        std::size_t who;
        std::vector<std::uint64_t> by_mcs = std::vector<std::uint64_t>(12, 0);
        void TxPsdu(ns3::WifiConstPsduMap map, ns3::WifiTxVector tv, double) {
            using namespace ns3;
            for (const auto& [staId, ps] : map) {
                WifiMode m = tv.GetMode(staId);
                int mc = int(m.GetModulationClass());
                int mcs = mc == int(WIFI_MOD_CLASS_HE) ? int(m.GetMcsValue()) : -1;
                if (bss->trace_) {
                    char buf[256];
                    std::snprintf(buf, sizeof buf, "%lld psdu %s mc=%d mcs=%d bw=%u size=%u mpdus=%zu",
                                  (long long)Simulator::Now().GetNanoSeconds(), bss->Label(who).c_str(), mc, mcs,
                                  unsigned(tv.GetChannelWidth()), ps->GetSize(), ps->GetNMpdus());
                    bss->trace_(buf);
                }
                if (mcs >= 0 && mcs < 12 && ps->GetNMpdus() > 0 && (*ps->begin())->GetHeader().IsQosData())
                    ++by_mcs[std::size_t(mcs)];
            }
        }
        void PayloadBegin(ns3::WifiTxVector tv, ns3::Time) {
            using namespace ns3;
            RxInfo& r = bss->last_[who];
            r.mcs = -1;
            if (!tv.IsMu()) {
                WifiMode m = tv.GetMode();
                if (m.GetModulationClass() == WIFI_MOD_CLASS_HE) r.mcs = int(m.GetMcsValue());
            }
            r.width_mhz = unsigned(tv.GetChannelWidth());
        }
        bool Receive(ns3::Ptr<ns3::NetDevice>, ns3::Ptr<const ns3::Packet> p, std::uint16_t protocol,
                     const ns3::Address& from) {
            using namespace ns3;
            RxInfo r = bss->last_[who];
            const std::optional<dBm_u> rssi = bss->dev_[who]->GetRemoteStationManager()->GetMostRecentRssi(
                Mac48Address::ConvertFrom(from));
            r.has_rssi = rssi.has_value();
            r.rssi_dbm = rssi.value_or(0.0);
            if (bss->deliver_) bss->deliver_(who, p, protocol, r);
            return true;
        }
    };

    BssConfig cfg_;
    Deliver deliver_;
    Line trace_;
    std::vector<ns3::Ptr<ns3::WifiNetDevice>> dev_;
    std::vector<RxInfo> last_;
    std::vector<Hook> hooks_;
};

}  // namespace ns3dev_bss

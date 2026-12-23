#pragma once
// The first real import of sim/modules/ns3host (sim/docs/ns3host.md, "802.11ax"): ns-3.46's
// WifiNetDevice with its HE MAC and PHY, one access point and one station.
// Plain ns-3.46 API code, included unchanged by the native oracle
// (~/netlab-oracles/ns3/host-wifi/wifi_native.cc) and by the hosted test
// (sim/modules/ns3host/tests/test_wifi.cpp).
//
// 802.11ax, 5 GHz channel 36 (20 MHz), YansWifiChannelHelper::Default() (log-distance loss,
// constant-speed delay), IdealWifiManager (the MCS follows the measured SNR, so it is a result),
// station at `distance_m` from the access point, ConstantPositionMobilityModel. Downlink only:
// a packet-socket client at the access point offers 1500-byte packets every 40 us (300 Mbit/s,
// above any 20 MHz single-stream HE rate), a server at the station counts them. The station
// associates through beacons and probe/association exchanges, the block-ack agreement forms
// on its own. Goodput is what the station's server received in [warmup_s, stop_s).
#include "ns3/callback.h"
#include "ns3/mobility-helper.h"
#include "ns3/net-device-container.h"
#include "ns3/node-container.h"
#include "ns3/nstime.h"
#include "ns3/packet-socket-address.h"
#include "ns3/packet-socket-client.h"
#include "ns3/packet-socket-helper.h"
#include "ns3/packet-socket-server.h"
#include "ns3/packet.h"
#include "ns3/position-allocator.h"
#include "ns3/rng-seed-manager.h"
#include "ns3/simulator.h"
#include "ns3/ssid.h"
#include "ns3/string.h"
#include "ns3/uinteger.h"
#include "ns3/vector.h"
#include "ns3/wifi-helper.h"
#include "ns3/wifi-mac-helper.h"
#include "ns3/wifi-mpdu.h"
#include "ns3/wifi-net-device.h"
#include "ns3/wifi-phy.h"
#include "ns3/wifi-psdu.h"
#include "ns3/wifi-tx-vector.h"
#include "ns3/yans-wifi-helper.h"

#include <array>

#include "trace_recorder.hpp"

namespace ns3host_scenario {

struct WifiHeParams {
    std::uint32_t seed = 1;
    std::uint64_t run = 1;
    double distance_m = 10.0;
    double warmup_s = 1.0;
    double stop_s = 2.0;
};

struct WifiHeResult {
    std::uint64_t rx_bytes = 0;         // received in [warmup_s, stop_s)
    std::uint64_t rx_packets = 0;
    std::array<std::uint64_t, 12> data_psdus_by_mcs{};  // HE data PSDUs the AP sent, by MCS
    double goodput_mbps(const WifiHeParams& p) const {
        return double(rx_bytes) * 8.0 / (p.stop_s - p.warmup_s) / 1e6;
    }
    int dominant_mcs() const {
        int best = -1;
        std::uint64_t n = 0;
        for (int i = 0; i < 12; ++i)
            if (data_psdus_by_mcs[std::size_t(i)] > n) n = data_psdus_by_mcs[std::size_t(i)], best = i;
        return best;
    }
};

struct WifiHeCtx {
    const WifiHeParams* p;
    TraceRecorder* rec;
    WifiHeResult* res;
};

inline void BuildWifiHe(const WifiHeParams& p, TraceRecorder& rec, WifiHeResult& res, WifiHeCtx& ctx) {
    using namespace ns3;
    RngSeedManager::SetSeed(p.seed);
    RngSeedManager::SetRun(p.run);
    ctx = WifiHeCtx{&p, &rec, &res};

    NodeContainer ap, sta;
    ap.Create(1);
    sta.Create(1);

    WifiHelper wifi;
    wifi.SetStandard(WIFI_STANDARD_80211ax);
    wifi.SetRemoteStationManager("ns3::IdealWifiManager");
    YansWifiChannelHelper channel = YansWifiChannelHelper::Default();
    YansWifiPhyHelper phy;
    phy.SetChannel(channel.Create());
    phy.Set("ChannelSettings", StringValue("{36, 20, BAND_5GHZ, 0}"));

    WifiMacHelper mac;
    Ssid ssid("netlab-ns3host");
    mac.SetType("ns3::StaWifiMac", "Ssid", SsidValue(ssid));
    NetDeviceContainer staDev = wifi.Install(phy, mac, sta);
    mac.SetType("ns3::ApWifiMac", "Ssid", SsidValue(ssid));
    NetDeviceContainer apDev = wifi.Install(phy, mac, ap);

    MobilityHelper mobility;
    Ptr<ListPositionAllocator> pos = CreateObject<ListPositionAllocator>();
    pos->Add(Vector(0.0, 0.0, 0.0));
    pos->Add(Vector(p.distance_m, 0.0, 0.0));
    mobility.SetPositionAllocator(pos);
    mobility.SetMobilityModel("ns3::ConstantPositionMobilityModel");
    mobility.Install(ap);
    mobility.Install(sta);

    PacketSocketHelper sockets;
    sockets.Install(ap);
    sockets.Install(sta);

    PacketSocketAddress remote;
    remote.SetSingleDevice(apDev.Get(0)->GetIfIndex());
    remote.SetPhysicalAddress(staDev.Get(0)->GetAddress());
    remote.SetProtocol(1);
    Ptr<PacketSocketClient> client = CreateObject<PacketSocketClient>();
    client->SetRemote(remote);
    client->SetAttribute("PacketSize", UintegerValue(1500));
    client->SetAttribute("Interval", TimeValue(MicroSeconds(40)));
    client->SetAttribute("MaxPackets", UintegerValue(0));
    ap.Get(0)->AddApplication(client);
    client->SetStartTime(Seconds(0.5));

    PacketSocketAddress local;
    local.SetSingleDevice(staDev.Get(0)->GetIfIndex());
    local.SetProtocol(1);
    Ptr<PacketSocketServer> server = CreateObject<PacketSocketServer>();
    server->SetLocal(local);
    sta.Get(0)->AddApplication(server);
    server->SetStartTime(Seconds(0));
    server->TraceConnectWithoutContext(
        "Rx", MakeBoundCallback(
                  +[](WifiHeCtx* c, Ptr<const Packet> pkt, const Address&) {
                      Time now = Simulator::Now();
                      c->rec->linef("%lld rx-app uid=%llu len=%u", (long long)now.GetNanoSeconds(),
                                    (unsigned long long)pkt->GetUid(), pkt->GetSize());
                      if (now >= Seconds(c->p->warmup_s) && now < Seconds(c->p->stop_s)) {
                          c->res->rx_bytes += pkt->GetSize();
                          ++c->res->rx_packets;
                      }
                  },
                  &ctx));

    // Every PSDU either side puts on the air: time, sender, modulation class, MCS, width, PSDU
    // size and MPDU count.
    auto psdu = [&](NetDeviceContainer& d, unsigned who) {
        Ptr<WifiPhy> wphy = DynamicCast<WifiNetDevice>(d.Get(0))->GetPhy();
        wphy->TraceConnectWithoutContext(
            "PhyTxPsduBegin",
            MakeBoundCallback(
                +[](WifiHeCtx* c, unsigned w, WifiConstPsduMap map, WifiTxVector tv, double) {
                    for (const auto& [staId, ps] : map) {
                        WifiMode m = tv.GetMode(staId);
                        int mc = int(m.GetModulationClass());
                        int mcs = mc == int(WIFI_MOD_CLASS_HE) ? int(m.GetMcsValue()) : -1;
                        c->rec->linef("%lld psdu %s mc=%d mcs=%d bw=%u size=%u mpdus=%zu",
                                      (long long)Simulator::Now().GetNanoSeconds(), w ? "sta" : "ap", mc,
                                      mcs, unsigned(tv.GetChannelWidth()), ps->GetSize(), ps->GetNMpdus());
                        if (w == 0 && mcs >= 0 && mcs < 12 && ps->GetNMpdus() > 0 &&
                            (*ps->begin())->GetHeader().IsQosData())
                            ++c->res->data_psdus_by_mcs[std::size_t(mcs)];
                    }
                },
                &ctx, who));
    };
    psdu(apDev, 0);
    psdu(staDev, 1);

    Simulator::Stop(Seconds(p.stop_s));
}

}  // namespace ns3host_scenario

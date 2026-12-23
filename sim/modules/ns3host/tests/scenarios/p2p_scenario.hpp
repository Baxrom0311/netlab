#pragma once
// The point-to-point gate scenario of sim/modules/ns3host (sim/docs/ns3host.md, "The gate").
// Plain ns-3.46 API code: the oracle (~/netlab-oracles/ns3/host-p2p/p2p_native.cc) and the
// hosted test (sim/modules/ns3host/tests/test_p2p.cpp) both include this file, so the two runs
// build the same model from the same source; only the SimulatorImpl under it differs.
//
// Two nodes, one 5 Mbit/s / 2 ms point-to-point link, packet sockets, a 1000-byte flow every
// 1.4 ms from node 0 (above the link rate, so the 100-packet drop-tail queue overflows) and a
// 300-byte flow every 3 ms back, a RateErrorModel dropping 2 % of what node 1 receives (the
// RandomVariableStream path: seed, run and stream index). Stop at 2 s.
// Headers by name, not the *-module.h aggregates, so that the vendored subset needs only what
// the model uses (sim/third_party/ns3/PROVENANCE.md).
#include "ns3/callback.h"
#include "ns3/config.h"
#include "ns3/double.h"
#include "ns3/error-model.h"
#include "ns3/net-device-container.h"
#include "ns3/node-container.h"
#include "ns3/nstime.h"
#include "ns3/packet-socket-address.h"
#include "ns3/packet-socket-client.h"
#include "ns3/packet-socket-helper.h"
#include "ns3/packet-socket-server.h"
#include "ns3/packet.h"
#include "ns3/point-to-point-helper.h"
#include "ns3/pointer.h"
#include "ns3/rng-seed-manager.h"
#include "ns3/simulator.h"
#include "ns3/string.h"
#include "ns3/uinteger.h"

#include <cstdio>
#include <string>

#include "trace_recorder.hpp"

namespace ns3host_scenario {

struct P2pParams {
    std::uint32_t seed = 1;
    std::uint64_t run = 1;
    double stop_s = 2.0;
    double error_rate = 0.02;
};

inline void BuildP2p(const P2pParams& p, TraceRecorder& rec) {
    using namespace ns3;
    RngSeedManager::SetSeed(p.seed);
    RngSeedManager::SetRun(p.run);

    NodeContainer nodes;
    nodes.Create(2);
    PointToPointHelper link;
    link.SetDeviceAttribute("DataRate", StringValue("5Mbps"));
    link.SetChannelAttribute("Delay", StringValue("2ms"));
    NetDeviceContainer devs = link.Install(nodes);

    Ptr<RateErrorModel> em = CreateObject<RateErrorModel>();
    em->SetAttribute("ErrorRate", DoubleValue(p.error_rate));
    em->SetAttribute("ErrorUnit", StringValue("ERROR_UNIT_PACKET"));
    devs.Get(1)->SetAttribute("ReceiveErrorModel", PointerValue(em));

    PacketSocketHelper sockets;
    sockets.Install(nodes);

    auto flow = [&](uint32_t from, uint32_t to, uint32_t size, Time interval, double start) {
        PacketSocketAddress addr;
        addr.SetSingleDevice(devs.Get(from)->GetIfIndex());
        addr.SetPhysicalAddress(devs.Get(to)->GetAddress());
        addr.SetProtocol(0x0800);  // PppHeader maps only IPv4 and IPv6; the payload is opaque
        Ptr<PacketSocketClient> c = CreateObject<PacketSocketClient>();
        c->SetRemote(addr);
        c->SetAttribute("PacketSize", UintegerValue(size));
        c->SetAttribute("Interval", TimeValue(interval));
        c->SetAttribute("MaxPackets", UintegerValue(0));
        nodes.Get(from)->AddApplication(c);
        c->SetStartTime(Seconds(start));

        PacketSocketAddress local;
        local.SetSingleDevice(devs.Get(to)->GetIfIndex());
        local.SetProtocol(0x0800);
        Ptr<PacketSocketServer> s = CreateObject<PacketSocketServer>();
        s->SetLocal(local);
        nodes.Get(to)->AddApplication(s);
        s->SetStartTime(Seconds(0));
        s->TraceConnectWithoutContext(
            "Rx", MakeBoundCallback(
                      +[](TraceRecorder* r, uint32_t n, Ptr<const Packet> pkt, const Address&) {
                          r->linef("%lld rx-app n%u uid=%llu len=%u",
                                   (long long)Simulator::Now().GetNanoSeconds(), n,
                                   (unsigned long long)pkt->GetUid(), pkt->GetSize());
                      },
                      &rec, to));
    };
    flow(0, 1, 1000, MicroSeconds(1400), 0.1);
    flow(1, 0, 300, MilliSeconds(3), 0.15);

    // Device traces through Config, so that the per-world NodeList and Config root are used.
    auto dev = [&](const char* source, const char* tag) {
        Config::Connect(std::string("/NodeList/*/DeviceList/*/$ns3::PointToPointNetDevice/") + source,
                        MakeBoundCallback(
                            +[](TraceRecorder* r, const char* t, std::string ctx, Ptr<const Packet> pkt) {
                                // ctx is "/NodeList/<n>/DeviceList/<d>/..."; keep the node number
                                unsigned n = 0;
                                std::sscanf(ctx.c_str(), "/NodeList/%u", &n);
                                r->linef("%lld %s n%u uid=%llu len=%u",
                                         (long long)Simulator::Now().GetNanoSeconds(), t, n,
                                         (unsigned long long)pkt->GetUid(), pkt->GetSize());
                            },
                            &rec, tag));
    };
    dev("MacTx", "mac-tx");
    dev("MacTxDrop", "mac-tx-drop");
    dev("PhyTxBegin", "phy-tx");
    dev("PhyRxEnd", "phy-rx");
    dev("PhyRxDrop", "phy-rx-drop");
    dev("MacRx", "mac-rx");

    Simulator::Stop(Seconds(p.stop_s));
}

}  // namespace ns3host_scenario

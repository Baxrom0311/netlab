#pragma once
// The native side of sim/docs/ns3dev.md, "The native comparison": src/bss.hpp's BSS with the #297
// step-3 gate's traffic - a packet-socket client at the access point - run by ns-3's own
// DefaultSimulatorImpl. The same lines the hosted access point writes to its "ns-3 Trace File".
// Plain ns-3.46 API and the standard library: ~/netlab-oracles/ns3/ns3dev-wifi/ compiles this file
// unchanged against the installed ns-3.46.
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

#include "bss.hpp"
#include "ns3/node-list.h"
#include "ns3/packet-socket-address.h"
#include "ns3/packet-socket-client.h"
#include "ns3/packet-socket-helper.h"
#include "ns3/uinteger.h"

namespace ns3dev_native {

struct Traffic {
    std::uint32_t msdu_bytes = 1500;
    double interval_s = 40e-6;
    double start_s = 0.5;
    double stop_s = 2.0;
    double warmup_s = 1.0;
};

struct Run {
    std::vector<std::string> lines;
    std::uint64_t rx_bytes = 0, rx_packets = 0;  // at the station, in [warmup_s, stop_s)
};

// Builds into the selected world; the caller runs it. `bss`, `t` and `out` must outlive the run.
inline void Build(ns3dev_bss::Bss& bss, const ns3dev_bss::BssConfig& c, const Traffic& t, Run& out) {
    using namespace ns3;
    bss.Build(
        c,
        [&out, &t](std::size_t who, Ptr<const Packet> p, std::uint16_t, const ns3dev_bss::RxInfo&) {
            const Time now = Simulator::Now();
            char buf[128];
            std::snprintf(buf, sizeof buf, "%lld %s uid=%llu len=%u", (long long)now.GetNanoSeconds(),
                          who == 0 ? "rx-ap" : "rx-app", (unsigned long long)p->GetUid(), p->GetSize());
            out.lines.emplace_back(buf);
            if (who != 0 && now >= Seconds(t.warmup_s) && now < Seconds(t.stop_s)) {
                out.rx_bytes += p->GetSize();
                ++out.rx_packets;
            }
        },
        [&out](const char* line) { out.lines.emplace_back(line); });
    Ptr<Node> ap = NodeList::GetNode(bss.NodeId(0));
    Ptr<Node> sta = NodeList::GetNode(bss.NodeId(1));
    PacketSocketHelper sockets;
    sockets.Install(ap);
    sockets.Install(sta);
    PacketSocketAddress remote;
    remote.SetSingleDevice(bss.Device(0)->GetIfIndex());
    remote.SetPhysicalAddress(bss.Device(1)->GetAddress());
    remote.SetProtocol(1);
    Ptr<PacketSocketClient> client = CreateObject<PacketSocketClient>();
    client->SetRemote(remote);
    client->SetAttribute("PacketSize", UintegerValue(t.msdu_bytes));
    client->SetAttribute("Interval", TimeValue(NanoSeconds(static_cast<std::uint64_t>(std::llround(t.interval_s * 1e9)))));
    client->SetAttribute("MaxPackets", UintegerValue(0));
    ap->AddApplication(client);
    client->SetStartTime(NanoSeconds(static_cast<std::uint64_t>(std::llround(t.start_s * 1e9))));
    Simulator::Stop(NanoSeconds(static_cast<std::uint64_t>(std::llround(t.stop_s * 1e9))));
}

// FNV-1a 64 over the lines, each terminated by '\n': the digest of a trace file.
inline std::uint64_t digest(const std::vector<std::string>& lines) {
    std::uint64_t h = 0xcbf29ce484222325ull;
    for (const auto& l : lines) {
        for (char ch : l) {
            h ^= static_cast<unsigned char>(ch);
            h *= 0x100000001b3ull;
        }
        h ^= static_cast<unsigned char>('\n');
        h *= 0x100000001b3ull;
    }
    return h;
}

}  // namespace ns3dev_native

#pragma once
// 5G NR through 5G-LENA (CTTC's nr module, v4.1.1, the release for ns-3.46): the smallest
// scenario that exercises a gNB and a UE end to end (sim/docs/ns3host.md, "5G NR").
// Plain ns-3.46 + nr API code, included unchanged by the native oracle
// (~/netlab-oracles/ns3/nr/minimal/nr_native.cc) and by the hosted test.
//
// One gNB at 10 m height and one UE at `distance_m` and 1.5 m, ConstantPositionMobilityModel.
// One band of one component carrier and one bandwidth part, 3.5 GHz, 20 MHz, numerology 1;
// 3GPP UMi with the LOS condition forced, no shadowing, channel never updated; ideal
// beamforming in the direct-path direction; isotropic 1x1 antennas at both ends. No EPC: the
// data radio bearer is activated by NrHelper::ActivateDataRadioBearer when the RRC connection
// is established, and IPv4 datagrams are handed to the gNB's NetDevice with the bearer tag, as
// 5G-LENA's own RAN-only examples do (cttc-3gpp-channel-simple-ran.cc). The UE's NetDevice
// hands them up to a receive callback. Traffic: `packet_bytes`-byte datagrams (a 20-byte IPv4
// header and the payload) every `interval_us` from `start_s`. Goodput is what the UE received in
// [warmup_s, stop_s).
#include "ns3/isotropic-antenna-model.h"
#include "ns3/callback.h"
#include "ns3/config.h"
#include "ns3/ideal-beamforming-algorithm.h"
#include "ns3/ideal-beamforming-helper.h"
#include "ns3/ipv4-header.h"
#include "ns3/ipv4-l3-protocol.h"
#include "ns3/mobility-helper.h"
#include "ns3/net-device-container.h"
#include "ns3/node-container.h"
#include "ns3/nr-channel-helper.h"
#include "ns3/nr-eps-bearer-tag.h"
#include "ns3/nr-eps-bearer.h"
#include "ns3/nr-epc-helper.h"
#include "ns3/nr-gnb-net-device.h"
#include "ns3/nr-helper.h"
#include "ns3/nr-phy-mac-common.h"
#include "ns3/nr-ue-net-device.h"
#include "ns3/nr-ue-rrc.h"
#include "ns3/nstime.h"
#include "ns3/packet.h"
#include "ns3/position-allocator.h"
#include "ns3/rng-seed-manager.h"
#include "ns3/simulator.h"
#include "ns3/three-gpp-channel-model.h"
#include "ns3/uinteger.h"
#include "ns3/boolean.h"
#include "ns3/enum.h"
#include "ns3/nr-gnb-rrc.h"
#include "ns3/pointer.h"
#include "ns3/vector.h"

#include <array>
#include <cstdint>

#include "trace_recorder.hpp"

namespace ns3host_scenario {

struct NrParams {
    std::uint32_t seed = 1;
    std::uint64_t run = 1;
    double distance_m = 20.0;
    double frequency_hz = 3.5e9;
    double bandwidth_hz = 20e6;
    std::uint16_t numerology = 1;
    std::uint32_t packet_bytes = 1000;  // the IPv4 datagram
    double interval_us = 200;
    double start_s = 0.4;
    double warmup_s = 0.5;
    double stop_s = 1.0;
};

struct NrResult {
    std::uint64_t rx_bytes = 0, rx_packets = 0;  // in [warmup_s, stop_s)
    std::uint64_t sent = 0, tbs = 0, corrupt_tbs = 0;
    std::array<std::uint64_t, 29> dl_tbs_by_mcs{};
    double goodput_mbps(const NrParams& p) const { return double(rx_bytes) * 8.0 / (p.stop_s - p.warmup_s) / 1e6; }
    int dominant_mcs() const {
        int best = -1;
        std::uint64_t n = 0;
        for (int i = 0; i < 29; ++i)
            if (dl_tbs_by_mcs[std::size_t(i)] > n) n = dl_tbs_by_mcs[std::size_t(i)], best = i;
        return best;
    }
};

struct NrCtx {
    const NrParams* p = nullptr;
    TraceRecorder* rec = nullptr;
    NrResult* res = nullptr;
    ns3::Ptr<ns3::NetDevice> gnb, ue;
    // The helpers live as long as the run: the beamforming helper schedules its own updates
    // against itself, as 5G-LENA's examples keep theirs alive in main.
    ns3::Ptr<ns3::Object> helper, beamforming, channel;
};

inline void NrSendOne(NrCtx* c) {
    using namespace ns3;
    Ptr<NrUeRrc> rrc = DynamicCast<NrUeNetDevice>(c->ue)->GetRrc();
    if (rrc->GetState() == NrUeRrc::CONNECTED_NORMALLY) {
        Ptr<Packet> pkt = Create<Packet>(c->p->packet_bytes - 20);
        Ipv4Header ip;
        ip.SetSource(Ipv4Address("10.0.0.1"));
        ip.SetDestination(Ipv4Address("10.0.0.2"));
        ip.SetProtocol(17);
        ip.SetPayloadSize(static_cast<std::uint16_t>(c->p->packet_bytes - 20));
        ip.SetTtl(64);
        pkt->AddHeader(ip);
        pkt->AddPacketTag(NrEpsBearerTag(rrc->GetRnti(), 1));
        c->rec->linef("%lld tx-app uid=%llu len=%u", (long long)Simulator::Now().GetNanoSeconds(),
                      (unsigned long long)pkt->GetUid(), pkt->GetSize());
        c->gnb->Send(pkt, c->ue->GetAddress(), Ipv4L3Protocol::PROT_NUMBER);
        ++c->res->sent;
    }
    Simulator::Schedule(NanoSeconds(static_cast<std::uint64_t>(c->p->interval_us * 1000.0 + 0.5)), &NrSendOne, c);
}

inline void BuildNr(const NrParams& p, TraceRecorder& rec, NrResult& res, NrCtx& ctx) {
    using namespace ns3;
    RngSeedManager::SetSeed(p.seed);
    RngSeedManager::SetRun(p.run);
    ctx.p = &p;
    ctx.rec = &rec;
    ctx.res = &res;

    NodeContainer gnbNodes, ueNodes;
    gnbNodes.Create(1);
    ueNodes.Create(1);
    MobilityHelper mobility;
    Ptr<ListPositionAllocator> pos = CreateObject<ListPositionAllocator>();
    pos->Add(Vector(0.0, 0.0, 10.0));
    pos->Add(Vector(p.distance_m, 0.0, 1.5));
    mobility.SetPositionAllocator(pos);
    mobility.SetMobilityModel("ns3::ConstantPositionMobilityModel");
    mobility.Install(gnbNodes);
    mobility.Install(ueNodes);

    Ptr<IdealBeamformingHelper> beamforming = CreateObject<IdealBeamformingHelper>();
    beamforming->SetAttribute("BeamformingMethod", TypeIdValue(DirectPathBeamforming::GetTypeId()));
    Ptr<NrHelper> nr = CreateObject<NrHelper>();
    nr->SetBeamformingHelper(beamforming);

    Ptr<NrChannelHelper> channel = CreateObject<NrChannelHelper>();
    channel->ConfigureFactories("UMi", "LOS", "ThreeGpp");
    channel->SetPathlossAttribute("ShadowingEnabled", BooleanValue(false));
    Config::SetDefault("ns3::ThreeGppChannelModel::UpdatePeriod", TimeValue(MilliSeconds(0)));
    // Without an EPC the gNB's default bearer mapping is RLC saturation mode, which has no PDCP
    // and carries no packets; NrHelper sets UM when it has an EPC, and so does this.
    Config::SetDefault("ns3::NrGnbRrc::EpsBearerToRlcMapping", EnumValue(NrGnbRrc::RLC_UM_ALWAYS));

    CcBwpCreator bwps;
    CcBwpCreator::SimpleOperationBandConf conf(p.frequency_hz, p.bandwidth_hz, 1);
    OperationBandInfo band = bwps.CreateOperationBandContiguousCc(conf);
    channel->AssignChannelsToBands({band});
    BandwidthPartInfoPtrVector all = CcBwpCreator::GetAllBwps({band});

    nr->SetUeAntennaAttribute("NumRows", UintegerValue(1));
    nr->SetUeAntennaAttribute("NumColumns", UintegerValue(1));
    nr->SetUeAntennaAttribute("AntennaElement", PointerValue(CreateObject<IsotropicAntennaModel>()));
    nr->SetGnbAntennaAttribute("NumRows", UintegerValue(1));
    nr->SetGnbAntennaAttribute("NumColumns", UintegerValue(1));
    nr->SetGnbAntennaAttribute("AntennaElement", PointerValue(CreateObject<IsotropicAntennaModel>()));
    nr->SetGnbPhyAttribute("Numerology", UintegerValue(p.numerology));

    NetDeviceContainer gnbDev = nr->InstallGnbDevice(gnbNodes, all);
    NetDeviceContainer ueDev = nr->InstallUeDevice(ueNodes, all);
    std::int64_t stream = 1;
    stream += nr->AssignStreams(gnbDev, stream);
    stream += nr->AssignStreams(ueDev, stream);
    ctx.gnb = gnbDev.Get(0);
    ctx.ue = ueDev.Get(0);
    // The UE's side of the same choice: NrHelper turns RLC saturation mode off at the UE only
    // when it has an EPC (it would generate uplink filler the gNB cannot hand up).
    DynamicCast<NrUeNetDevice>(ctx.ue)->GetRrc()->SetUseRlcSm(false);
    ctx.helper = nr;
    ctx.beamforming = beamforming;
    ctx.channel = channel;

    nr->AttachToGnb(ueDev.Get(0), gnbDev.Get(0));
    nr->ActivateDataRadioBearer(ueDev, NrEpsBearer(NrEpsBearer::NGBR_VIDEO_TCP_DEFAULT));

    ctx.ue->SetReceiveCallback(MakeBoundCallback(
        +[](NrCtx* c, Ptr<NetDevice>, Ptr<const Packet> pkt, std::uint16_t, const Address&) {
            Time now = Simulator::Now();
            c->rec->linef("%lld rx-app uid=%llu len=%u", (long long)now.GetNanoSeconds(),
                          (unsigned long long)pkt->GetUid(), pkt->GetSize());
            if (now >= Seconds(c->p->warmup_s) && now < Seconds(c->p->stop_s)) {
                c->res->rx_bytes += pkt->GetSize();
                ++c->res->rx_packets;
            }
            return true;
        },
        &ctx));

    // Every downlink transport block the gNB's MAC schedules, and every one the UE's PHY
    // decodes, through Config so that the world's own NodeList and Config root are used.
    Config::ConnectWithoutContext(
        "/NodeList/*/DeviceList/*/BandwidthPartMap/*/NrGnbMac/DlScheduling",
        MakeBoundCallback(
            +[](NrCtx* c, NrSchedulingCallbackInfo i) {
                c->rec->linef("%lld dl-sched %u.%u.%u sym=%u+%u rnti=%u mcs=%u tb=%u ndi=%u rv=%u harq=%u",
                              (long long)Simulator::Now().GetNanoSeconds(), unsigned(i.m_frameNum),
                              unsigned(i.m_subframeNum), unsigned(i.m_slotNum), unsigned(i.m_symStart),
                              unsigned(i.m_numSym), unsigned(i.m_rnti), unsigned(i.m_mcs), unsigned(i.m_tbSize),
                              unsigned(i.m_ndi), unsigned(i.m_rv), unsigned(i.m_harqId));
            },
            &ctx));
    Config::ConnectWithoutContext(
        "/NodeList/*/DeviceList/*/ComponentCarrierMapUe/*/NrUePhy/SpectrumPhy/RxPacketTraceUe",
        MakeBoundCallback(
            +[](NrCtx* c, RxPacketTraceParams t) {
                c->rec->linef("%lld rx-tb %u.%u.%u sym=%u+%u rnti=%u mcs=%u rank=%u rv=%u tb=%u rbs=%u "
                              "sinr=%a min=%a tbler=%a corrupt=%d cqi=%u",
                              (long long)Simulator::Now().GetNanoSeconds(), unsigned(t.m_frameNum),
                              unsigned(t.m_subframeNum), unsigned(t.m_slotNum), unsigned(t.m_symStart),
                              unsigned(t.m_numSym), unsigned(t.m_rnti), unsigned(t.m_mcs), unsigned(t.m_rank),
                              unsigned(t.m_rv), unsigned(t.m_tbSize), unsigned(t.m_rbAssignedNum), t.m_sinr,
                              t.m_sinrMin, t.m_tbler, int(t.m_corrupt), unsigned(t.m_cqi));
                ++c->res->tbs;
                if (t.m_corrupt) ++c->res->corrupt_tbs;
                if (t.m_mcs < 29) ++c->res->dl_tbs_by_mcs[t.m_mcs];
            },
            &ctx));

    Simulator::Schedule(Seconds(p.start_s), &NrSendOne, &ctx);
    Simulator::Stop(Seconds(p.stop_s));
}

}  // namespace ns3host_scenario

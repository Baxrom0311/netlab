/*
 * NETLAB ADDITION - not part of ns-3.46. Written for netlab's sim/modules/ns3host (issue #297);
 * GPL-2.0-only like the code around it. See sim/third_party/ns3/PROVENANCE.md.
 *
 * ns-3 keeps one simulation per process in globals: the simulator implementation, the RNG seed,
 * run and stream counter, NodeList, ChannelList, Names, the Config root, the packet and PPDU uid
 * counters, the MAC address allocators. netlab hosts many ns-3 simulations ("worlds") in one
 * process, each inside one module of its kernel, several of them running at once on different
 * threads. Every such global of the vendored subset is moved into a World, and the code that
 * used it reads the world selected on the calling thread instead (each place is marked
 * NETLAB MODIFICATION in the source and listed in PROVENANCE.md).
 *
 * What stays process-wide is filled in before any world runs and only read afterwards: the
 * TypeId registry, the GlobalValue list, the WifiMode factory, the address-type registry, the
 * log components. Each place that writes one of them calls AssertSetup(), which aborts while a
 * hosted event is executing anywhere in the process, so "read-only once running" is checked on
 * every run rather than argued.
 */
#ifndef NS3_NETLAB_WORLD_H
#define NS3_NETLAB_WORLD_H

#include "event-id.h"

#include <cstdint>
#include <memory>
#include <optional>

namespace ns3
{

class SimulatorImpl;

namespace host
{

/** A source of uniform deviates in (0,1) standing in for RngStream's own MRG32k3a code. */
class UniformSource
{
  public:
    virtual ~UniformSource() = default;
    virtual double RandU01() = 0;
    virtual std::unique_ptr<UniformSource> Clone() const = 0;
};

/** Makes the source for RngStream(seed, stream, substream); `ctx` is World::uniformContext. */
using UniformSourceFactory = std::unique_ptr<UniformSource> (*)(uint32_t seed,
                                                                uint64_t stream,
                                                                uint64_t substream,
                                                                void* ctx);

/** One ns-3 simulation's share of what ns-3.46 keeps in globals. */
struct World
{
    World();
    ~World();
    World(const World&) = delete;
    World& operator=(const World&) = delete;

    // core/model/simulator.cc: PeekImpl()::impl and Simulator::m_stopEvent
    SimulatorImpl* simulator = nullptr;
    EventId stopEvent;
    // core/model/rng-seed-manager.cc: the seed and run set by SetSeed/SetRun (unset: the global
    // values g_rngSeed and g_rngRun, as upstream), and g_nextStreamIndex
    std::optional<uint32_t> rngSeed;
    std::optional<uint64_t> rngRun;
    uint64_t nextStreamIndex = 0;
    // core/model/rng-stream.cc: when set, RngStream draws from this instead of its own code
    UniformSourceFactory uniformFactory = nullptr;
    void* uniformContext = nullptr;
    // core/model/names.cc: Singleton<NamesPriv>; core/model/config.cc: Singleton<ConfigImpl>
    std::shared_ptr<void> names;
    std::shared_ptr<void> config;
    // network/model/node-list.cc, channel-list.cc: NodeListPriv::DoGet()::ptr and the like
    // (each a Ptr<NodeListPriv> or Ptr<ChannelListPriv>, held type-erased)
    std::shared_ptr<void> nodeListSlot;
    std::shared_ptr<void> channelListSlot;
    // network/model/packet.cc: Packet::m_globalUid (32 bits, as upstream); packet-metadata.cc:
    // m_chunkUid
    uint32_t packetUid = 0;
    uint16_t chunkUid = 0;
    // network/utils/mac{8,16,48,64}-address.cc: m_allocationIndex
    uint64_t mac8Index = 0;
    uint64_t mac16Index = 0;
    uint64_t mac48Index = 0;
    uint64_t mac64Index = 0;
    // spectrum/model/spectrum-model.cc: SpectrumModel::m_uidCount
    uint32_t spectrumModelUid = 0;
    // wifi/model/wifi-spectrum-value-helper.cc: g_wifiSpectrumModelMap
    std::shared_ptr<void> wifiSpectrumModels;
    // wifi/model/phy-entity.cc: PhyEntity::m_globalPpduUid
    uint64_t ppduUid = 0;

    // The 5G-LENA import (sim/third_party/ns3/PROVENANCE.md, "5G-LENA"):
    // antenna/model/phased-array-model.cc: PhasedArrayModel::m_idCounter and
    // m_outOfDateAntennaPairChannel (a SymmetricAdjacencyMatrix<bool>, held type-erased)
    uint32_t phasedArrayIdCounter = 0;
    std::shared_ptr<void> phasedArrayOutOfDate;
    // buildings/model/building-list.cc: BuildingListPriv::DoGet()::ptr
    std::shared_ptr<void> buildingListSlot;
    // contrib/nr/helper/nr-spectrum-value-helper.cc: g_nrSpectrumModelMap
    std::shared_ptr<void> nrSpectrumModels;
    // contrib/nr/model/nr-ue-mac.cc: NrUeMac::g_raPreambleId
    uint8_t nrRaPreambleId = 0;
    // contrib/nr/model/nr-rrc-protocol-ideal.cc: the two handover message maps and their counters
    std::shared_ptr<void> nrIdealRrcHandover;
};

/** The world selected on this thread. A thread with none selected uses the process's own world
 * (what static initialisation and a plain ns-3 program see), except while a hosted event is
 * executing anywhere: then it aborts, because that access would race with the hosted worlds. */
World& CurrentWorld();
/** Whether a world is selected on this thread. */
bool HasWorld();
/** Selects `w` on this thread (nullptr: none) and returns the previous selection. */
World* SelectWorld(World* w);

/** Brackets the execution of one hosted event on this thread (sim/modules/ns3host). */
void EnterDispatch();
void LeaveDispatch();

/** Once per process, before the first hosted world: what Simulator::Run does to the process
 * before running (Time::ClearMarkedTimes). Must run outside any dispatch. */
void PrepareProcess();

/** Aborts, naming `what`, if a hosted event is executing on any thread: `what` writes state
 * that every world shares and reads while it runs. */
void AssertSetup(const char* what);

} // namespace host
} // namespace ns3

#endif /* NS3_NETLAB_WORLD_H */

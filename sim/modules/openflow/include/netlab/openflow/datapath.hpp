// `of_datapath_v13`: the OpenFlow 1.3 switch datapath as a process model of this product, and the
// shared state one simulation's switches live in.
//
// Provenance: our own code, written against ONF TS-006 (OpenFlow 1.3.0, 25 June 2012). The
// process-model shape (a static `FsmDef` returned by `table()`, executives bound by name in
// `bind`, state described in `state_vars`) follows sim/docs/model-authoring.md and
// sim/modules/ethernet/src/bridge.cpp; the shared-state handle follows `EthShared`.
//
// ONE MODEL, NOT TWO. The channel is a class (channel.hpp) rather than a second process model,
// and this one process owns both it and the pipeline. The reason is that an OpenFlow channel has
// nothing to do that is not caused by the datapath or by the controller - it has no independent
// schedule but the echo timer - so a second module would exist only to be messaged by the first,
// and inventing a cross-module protocol between two halves of one switch would be a mechanism
// this product would then have to keep deterministic for no behaviour in return. A SECOND model
// becomes necessary the day 6.3.4's multiple controllers or 6.3.6's auxiliary connections land,
// because then there are several channels per datapath; neither is in this round.
//
// WHAT THE MODULE LOOKS LIKE IN A NODE. In-stream and out-stream i is OpenFlow port (i + 1) -
// "Ports are numbered starting from 1" (4.5) - for every i below `Port Count`. The stream whose
// index is `Port Count` is the one towards TCP, and `TcpApi::attach` finds the node's TCP module
// for itself. So a four-port switch is a module with five streams each way.
//
// DETERMINISM, AND WHAT MAKES IT TRUE HERE. Three things, each of which could have broken it:
//
//   1. Every container is ordered. `OfSwitch` holds `std::map`s; the shared registry is a vector
//      indexed by a handle stored in a simulation attribute, never a pointer map.
//   2. The channel's xids come from a per-switch counter, so two switches reaching a controller
//      in the same picosecond produce the same xids in the same order whatever thread ran them.
//      An address-derived or globally-counted xid would make the controller's view depend on the
//      partitioning, and the controller's replies would then arrive in a different order.
//   3. Nothing reads the wall clock or the thread id, and every time comes from `module().now()`.
//
// Two switches reaching the controller at the same simulated time are ordered by the kernel's own
// event keys, which are per-source counters owned by one partition - the property the kernel
// already guarantees and that this model therefore only has to avoid spoiling.
// `tests/test_datapath.cpp` proves it across 1/2/4 partitions and 1/2/4/8 threads.
#ifndef NETLAB_OPENFLOW_DATAPATH_HPP
#define NETLAB_OPENFLOW_DATAPATH_HPP

#include <cstdint>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

#include "netlab/openflow/channel.hpp"
#include "netlab/openflow/switch.hpp"
#include "netlab/packet/format.hpp"
#include "netlab/process/module.hpp"
#include "netlab/process/process.hpp"
#include "netlab/tcp/api.hpp"

namespace netlab::openflow {

// The packet format the channel's bytes travel in. A TCP application packet in this product
// carries a packet, so an OpenFlow write becomes one packet holding the bytes; `data` has no
// declared width, so the packet is charged exactly what it holds and TCP accounts for the right
// number of bytes.
inline constexpr std::string_view kChannelFormat = "of_channel_bytes";
inline constexpr std::string_view kChannelDataField = "data";
void register_formats(packet::FormatRegistry& reg);

// One simulation's OpenFlow switches: one `OfSwitch` per node that has a datapath module.
// Installed on the network the way `EthShared` is, so a model finds it without a global.
//
// THE MAP IS GUARDED, AND THAT IS NOT OPTIONAL. Each datapath creates its own switch in its own
// initialisation, and two datapaths in two partitions run those initialisations on two threads: an
// unguarded `std::map::emplace` from both is a data race, found here on 2026-12-21 by running the
// determinism test at three partitions. The lock covers creation and lookup only; the `OfSwitch`
// itself is touched by exactly one process and needs none. Determinism is unaffected either way,
// because the map is keyed by node id and ordered, so the order two partitions happened to insert
// in is not observable - but a race is a race whether or not it is observable today.
class OfShared {
  public:
    OfShared() = default;
    OfShared(const OfShared&) = delete;
    OfShared& operator=(const OfShared&) = delete;
    ~OfShared();

    static void install(process::Network& net, OfShared& s);
    static OfShared* of(process::Network& net);

    // The switch of `node`, created on first use with `cfg`.
    OfSwitch& switch_for(process::ObjId node, const SwitchConfigAttrs& cfg);
    OfSwitch* find(process::ObjId node);
    // The nodes that have a datapath, in node order. Copied out rather than exposed by reference,
    // because the map is guarded and a reference would escape the lock.
    std::vector<process::ObjId> nodes() const;

  private:
    mutable std::mutex mu_;
    std::map<process::ObjId, std::unique_ptr<OfSwitch>> switches_;
};

class OfDatapath final : public process::Process, private FrameCodec {
  public:
    static const process::FsmDef& table();
    const process::FsmDef& fsm() const override { return table(); }
    void bind(process::Binder& b) override;

    OfSwitch* datapath() { return sw_; }
    ControllerChannel& channel() { return chan_; }

  private:
    // states
    void init_enter();
    void connect_enter();
    void idle_exit();
    // conditions
    bool c_self() const;

    // FrameCodec
    std::optional<packet::Packet> frame_from_bytes(std::span<const std::byte> data) override;
    std::vector<std::byte> frame_to_bytes(const packet::Packet& frame) override;

    void read_attributes();
    void discover_ports();
    void try_connect();
    void on_self(int code);
    void on_stream();
    void drive(ChannelActions acts);
    void emit(SwitchActions acts);
    void flush();                       // writes the pending bytes to TCP as one packet
    void arm_echo();
    void arm_sweep();
    bool tracing() const;
    void log(const std::vector<std::string>& lines) const;
    void log1(const std::string& line) const;
    TimeNs now_ns() const;

    OfShared* shared_ = nullptr;
    OfSwitch* sw_ = nullptr;
    ControllerChannel chan_{ChannelConfig{}};
    tcp::TcpApi tcp_;
    tcp::TcpApi::Connection conn_{};
    SwitchConfigAttrs cfg_{};
    ChannelConfig chan_cfg_{};
    netaddr::Ipv4Address controller_{};
    std::uint32_t port_count_ = 0;
    int tcp_stream_ = -1;               // out-stream index towards TCP
    std::uint64_t sweep_interval_ns_ = 1'000'000'000ULL;
    std::uint64_t reconnect_ns_ = 1'000'000'000ULL;
    std::vector<std::byte> txbuf_;      // bytes waiting to go to TCP, like a socket's send buffer
    bool connecting_ = false;
    bool trace_ = false;
    TimeNs echo_armed_ = 0;  // the wake already scheduled, 0 = none
};

// Registers the format and the model. The one entry point `register_all_process_models` calls.
void register_models(process::Network& net);

}  // namespace netlab::openflow

#endif

#pragma once
// Point-to-point transmitter and receiver process models (the `hub_tx_*` / `hub_rx_*` modules of
// the studied node models) and the shared-bus medium.
//
// The transmitter serialises the frames of its channel, holds `point-to-point transmitter.busy`
// at 1 for the transmission delay and hands the frame to the far receiver after the link's
// propagation delay (the stream delay). The receiver holds `point-to-point receiver.busy` at 1
// from first-bit to last-bit arrival and delivers the frame to its module *before* the falling
// edge of that statistic, which is the event order the MAC and the hub FSMs rely on
// (sim/docs/spec-ethernet-arp.md section 6.2, acceptance test 38).
//
// Timing uses netlab::netmodel's pipeline arithmetic (`stages::transmission_delay`) and its
// `dpt_error`/`dpt_ecc` semantics: `ber` bit errors drawn binomially, a frame rejected when the
// error fraction exceeds the receiver's `ecc threshold`. Ethernet links default to ber = 0.
#include <optional>
#include <cstdint>
#include <deque>
#include <string_view>
#include <vector>

#include "netlab/core/time.hpp"
#include "netlab/ethernet/constants.hpp"
#include "netlab/process/kp.hpp"
#include "netlab/process/process.hpp"

namespace netlab::ethernet {

using process::AttrValue;
using process::Binder;
using process::Evhandle;
using process::FsmDef;
using process::ObjId;
using process::Process;
using process::Stathandle;

namespace stat_name {
inline constexpr std::string_view kTxBusy = "point-to-point transmitter.busy";
inline constexpr std::string_view kRxBusy = "point-to-point receiver.busy";
// The bus transmitter's own, under the reference's name: every coax node model of the library
// wires `[0].bus transmitter.busy` to its MAC's instat 2 (ethcoax/*.nd.m). Until 2026-12-23
// `eth_bus_tx` registered kTxBusy, the point-to-point name, which no device document names.
inline constexpr std::string_view kBusTxBusy = "bus transmitter.busy";
inline constexpr std::string_view kBusBusy = "bus receiver.busy";
inline constexpr std::string_view kBusCollision = "bus receiver.collision status";
// `eth_defer_v2`'s output statistic, the level the coax MAC reads on its instat 0.
inline constexpr std::string_view kDeference = "Ethcoax.Deference Variable";
}  // namespace stat_name

// Interrupt codes of the transceivers (self and remote).
enum TrxCode : int {
    kTrxTxDone = 101,   // self: end of transmission
    kTrxRxDone = 102,   // self: end of reception
    kTrxAbort = 103,    // remote: the sender aborted (jam); forwarded to the far receiver
};

// Self-interrupt codes of channel k > 0 (channel 0 keeps kTrxTxDone / kTrxRxDone, so a
// one-channel transceiver schedules exactly what it always has).
inline constexpr int kTrxTxDoneChannelBase = 2000;
inline constexpr int kTrxRxDoneChannelBase = 3000;
inline constexpr std::uint32_t kTrxMaxChannels = 1000;

// `eth_pt_tx`: one or more channels (the module's `channel count`). Channel i takes the frames of
// input stream i, serialises them at its own `data rate` with its own busy statistic, and hands
// each to the far receiver's channel i on output stream i, the link's carrier for that channel
// (process::Network::add_link). Channel 0's rate is the module's `data rate`; channel k's is its
// channel object's, else the module's. A frame on an input stream with no channel of that index
// goes to channel 0, as every frame did before there was more than one. The abort command is
// channel 0's: it is the channel the MAC commands (ethernet/ethernet_mac_v2.pr.c:593). On a link
// that is down when a frame's transmission would start, the frame is not transmitted: no busy
// statistic and no transmission time; the link's carrier loses it (finding K150).
class PtpTransmitter final : public Process {
public:
    static const FsmDef& table();
    const FsmDef& fsm() const override { return table(); }
    void bind(Binder& b) override;

private:
    struct Channel {
        double rate = kRate100M;
        bool busy = false;
        Evhandle done{};
        Stathandle busy_stat{};
        std::deque<packet::Packet> queue;
    };
    void init_enter();
    void idle_exit();
    void start_next(std::size_t ch);
    bool in_hub();
    // Whether this transmitter's link object is down now (process::Network::link_up); false
    // when it has none.
    bool link_down_now();

    std::vector<Channel> ch_;
    ObjId self_ = process::kInvalidObjId;
    ObjId peer_rx_ = process::kInvalidObjId;
    SimTime prop_delay_{};
    // Whether this transmitter is a hub's (finding W49), asked once, at the first frame: the hub
    // registers its protocol in its own begin-simulation interrupt, which may run after this
    // module's.
    std::optional<bool> in_hub_;
};

// `eth_pt_rx`: channel i takes what arrives on input stream i (the far transmitter's channel i)
// and delivers it on output stream i, with its own `data rate` and busy statistic. Arrivals on a
// stream with no channel of that index are channel 0's, and every frame of channel 0 leaves on
// output stream 0, as before. The abort the far transmitter forwards is channel 0's.
//
// A frame received while this receiver's node is disabled, at any instant from its first bit to
// its last, is not accepted (finding K152): the reference's `dpt_ecc` refuses one on the kernel's
// `OPC_TDA_PT_ND_FAIL` (`pipeline_stages/dpt_ecc.ps.c:31-33`). The bit errors are drawn first all
// the same, as `dpt_error` draws them without reading the flag, so the random stream is the one a
// run without the failure draws.
class PtpReceiver final : public Process {
public:
    static const FsmDef& table();
    const FsmDef& fsm() const override { return table(); }
    void bind(Binder& b) override;

private:
    struct Channel {
        double rate = kRate100M;
        Stathandle busy_stat{};
        Evhandle done{};
        struct Reception {
            packet::Packet pk;
            SimTime start;  // the first bit's arrival
        };
        std::deque<Reception> rx;  // receptions in flight (one on a point-to-point channel)
    };
    void init_enter();
    void idle_exit();
    void finish(std::size_t ch);

    double ber_ = 0;
    double ecc_threshold_ = 0;
    std::vector<Channel> ch_;
    ObjId self_ = process::kInvalidObjId;
    bool fed_by_hub();
    // Whether the transmitter at the far end of this receiver's link is a hub's (finding W49),
    // asked once, at the first frame.
    std::optional<bool> fed_by_hub_;
};

void register_transceiver_models(process::ProcessModelRegistry& reg);

}  // namespace netlab::ethernet

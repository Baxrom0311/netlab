#include "netlab/ethernet/transceiver.hpp"

#include <algorithm>
#include <utility>

#include "netlab/ethernet/formats.hpp"
#include "netlab/ethernet/topology.hpp"
#include "netlab/netmodel/pipeline.hpp"

namespace netlab::ethernet {

using namespace process::kp;

namespace {
double attr_dbl(ObjId obj, std::string_view name, double fallback) {
    double v = fallback;
    if (auto r = op_ima_obj_attr_get(obj, name, v); !r) return fallback;
    return v;
}
}  // namespace

// ---- transmitter ------------------------------------------------------------------------------

const FsmDef& PtpTransmitter::table() {
    static const FsmDef def = [] {
        FsmDef d;
        d.model = "eth_pt_tx";
        d.initial = "init";
        d.states = {
            {"init", true, "init", "", "read the channel data rate, register the busy statistic"},
            {"idle", false, "", "handle", "serialise transmissions on the channel"},
        };
        d.transitions = {{"init", "idle", "default", "", "tr_0"}, {"idle", "idle", "", "", "tr_1"}};
        d.attributes = {
            {"data rate", AttrValue{kRate100M}, "bits/sec", "channel 0 data rate", {}},
            {"delay", AttrValue{0.0}, "sec", "propagation delay of the attached link", {}},
            {"transceiver", AttrValue{std::string("tx")}, "", "marks the module as a transmitter", {}},
            {"peer rx", AttrValue{std::int64_t{-1}}, "", "object id of the receiver at the far end", {}},
        };
        d.intrpts.begsim = true;
        d.doc = "Point-to-point transmitter: transmission delay, busy statistic, abort command.";
        return d;
    }();
    return def;
}

void PtpTransmitter::bind(Binder& b) {
    b.exec("init", &PtpTransmitter::init_enter);
    b.exec("handle", &PtpTransmitter::idle_exit);
}

namespace {
// How many channels the module has, and channel k's rate: channel 0's is the module's own `data
// rate` (Network keeps the two in step), channel k's its channel object's, else the module's.
std::size_t channel_count_of(ObjId self) {
    std::int64_t n = 1;
    if (auto r = op_ima_obj_attr_get(self, "channel count", n); !r || n < 1) n = 1;
    return static_cast<std::size_t>(std::min<std::int64_t>(n, kTrxMaxChannels));
}
double channel_rate(ObjId self, process::ObjType type, std::size_t k, double module_rate) {
    if (k == 0) return module_rate;
    ObjId comp = process::kInvalidObjId;
    if (auto r = op_ima_obj_attr_get(self, "channel", comp); !r) return module_rate;
    auto chan = op_topo_child(comp, type, static_cast<int>(k));
    if (!chan) return module_rate;
    return attr_dbl(*chan, "data rate", module_rate);
}
}  // namespace

void PtpTransmitter::init_enter() {
    self_ = op_id_self().value_or(process::kInvalidObjId);
    const double rate = attr_dbl(self_, "data rate", kRate100M);
    // The far receiver, which an abort has to reach (idle_exit, kTrxAbort), and the time the
    // abort takes to reach it. `peer rx` and the transceiver's `delay` are what this module's own
    // builder writes; a network joined by link objects - every network built from the device
    // library - has neither and says both through the link, and peer_receiver_of and
    // link_delay_of read either. Reading only the attributes left the far receiver of a jammed
    // transmission busy for the whole frame: a hub then released its stations a frame time after
    // every collision, and they collided again until the backoff range outgrew the frame
    // (finding W54).
    prop_delay_ = link_delay_of(self_);
    peer_rx_ = peer_receiver_of(self_);
    ch_.resize(channel_count_of(self_));
    for (std::size_t k = 0; k < ch_.size(); ++k) {
        Channel& c = ch_[k];
        c.rate = channel_rate(self_, process::ObjType::PtTxCh, k, rate);
        // Channel 0's statistic is the one a document's `[0].` wire names, registered as it always
        // was; channel k's carries its channel number as the statistic's index.
        const int index = k == 0 ? OPC_STAT_INDEX_NONE : static_cast<int>(k);
        if (auto h = op_stat_reg(stat_name::kTxBusy, index, OPC_STAT_LOCAL)) c.busy_stat = *h;
        (void)op_stat_write(c.busy_stat, 0.0);
    }
}

// A hub repeats a frame as it arrives; it does not transmit it again. The reference's transmission
// delay stage for Ethernet links, eth_hub_txdel_bgutil.ps.c, asks once per channel whether the
// module feeding the transmitter registered the protocol `eth_hub`
// (oms_pipeline_tx_ch_mode_determine, oms_pipeline.ex.c: `result = EthC_From_Hub`) and then charges
// such a frame nothing: `if (chan_state_ptr->chan_mode == EthC_From_Hub) ... tx_delay = 0.0;`,
// "the transmission delay was already calculated enroute to the hub". The value goes into the
// packet's OPC_TDA_PT_TX_DELAY, which is also how long the far receiver is busy with the frame; no
// other stage of the pipeline (dpt_propdel_bgutil, error_zero_err, ecc_zero_err_bgutil) looks at
// the channel's mode. So both ends are instantaneous here: the hub's transmitter (in_hub) and the
// receiver its frames arrive at (PtpReceiver::fed_by_hub). Finding W49.
bool PtpTransmitter::in_hub() {
    if (!in_hub_) in_hub_ = node_has_protocol(node_of(self_), "eth_hub");
    return *in_hub_;
}

bool PtpReceiver::fed_by_hub() {
    if (fed_by_hub_) return *fed_by_hub_;
    bool hub = false;
    const ObjId here = node_of(self_);
    // The far transmitter: the source of the stream that carries the link, or, in a network built
    // with link objects, the transmitter on this receiver's link that is not this node's.
    for (const StreamRef& s : in_streams_of(self_))
        if (node_of(s.module) != here && node_has_protocol(node_of(s.module), "eth_hub")) hub = true;
    if (auto* m = op_kp_module(); m != nullptr && !hub) {
        const process::Network& net = m->network();
        if (const auto link = net.link_of(self_))
            for (ObjId tx : net.associations(*link, process::TopoAssoc::In, process::ObjType::PtTx))
                if (node_of(tx) != here && node_has_protocol(node_of(tx), "eth_hub")) hub = true;
    }
    fed_by_hub_ = hub;
    return hub;
}

bool PtpTransmitter::link_down_now() {
    auto* m = op_kp_module();
    if (m == nullptr) return false;
    const auto link = m->network().link_of(self_);
    return link && !m->network().link_up(*link, op_sim_time().value_or(SimTime{}));
}

void PtpTransmitter::start_next(std::size_t k) {
    Channel& c = ch_[k];
    // A frame that reaches the transmitter while its link is down is not transmitted: no busy
    // statistic, no transmission time, and the next frame is taken at once. It is handed to the
    // link's carrier all the same, which loses it and counts it (Network::link_drops). The
    // reference does this: in run `m` of the node-link-fail probe a frame sent on the disabled
    // link makes no busy-statistic interrupt at its sender and never arrives (finding K150).
    while (!c.queue.empty() && link_down_now()) {
        (void)op_pk_send(std::move(c.queue.front()), static_cast<int>(k));
        c.queue.pop_front();
    }
    if (c.queue.empty()) return;
    packet::Packet pk = std::move(c.queue.front());
    c.queue.pop_front();
    const std::uint64_t bits = pk.size_bits();
    c.busy = true;
    (void)op_stat_write(c.busy_stat, 1.0);
    const SimTime now = op_sim_time().value_or(SimTime{});
    const int code = k == 0 ? kTrxTxDone : kTrxTxDoneChannelBase + static_cast<int>(k);
    const SimTime on_the_wire = in_hub() ? SimTime{} : bit_time(bits, c.rate);  // W49
    if (auto ev = op_intrpt_schedule_self(now + on_the_wire, code)) c.done = *ev;
    // The frame reaches the far receiver when its first bit arrives: the stream carries the
    // link's propagation delay.
    (void)op_pk_send(std::move(pk), static_cast<int>(k));
}

void PtpTransmitter::idle_exit() {
    const process::Interrupt& in = intrpt();
    switch (in.type) {
        case process::IntrptType::Stream: {
            auto pk = op_pk_get(in.strm);
            if (!pk) return;
            const std::size_t k = in.strm >= 0 && static_cast<std::size_t>(in.strm) < ch_.size()
                                      ? static_cast<std::size_t>(in.strm)
                                      : 0;
            ch_[k].queue.push_back(std::move(*pk));
            if (!ch_[k].busy) start_next(k);
            return;
        }
        case process::IntrptType::Self: {
            std::size_t k = ch_.size();
            if (in.code == kTrxTxDone) k = 0;
            else if (in.code > kTrxTxDoneChannelBase && in.code < kTrxTxDoneChannelBase + static_cast<int>(ch_.size()))
                k = static_cast<std::size_t>(in.code - kTrxTxDoneChannelBase);
            if (k < ch_.size()) {
                Channel& c = ch_[k];
                c.busy = false;
                c.done = Evhandle{};
                (void)op_stat_write(c.busy_stat, 0.0);
                start_next(k);
            }
            return;
        }
        case process::IntrptType::Remote:
            if (in.code == kTrxAbort) {
                // The MAC jammed and aborted: stop the remainder of the frame and tell the far
                // receiver, which sees the truncated transmission after the propagation delay.
                Channel& c = ch_[0];
                if (c.busy) {
                    (void)op_ev_cancel_if_pending(c.done);
                    c.done = Evhandle{};
                    c.busy = false;
                    (void)op_stat_write(c.busy_stat, 0.0);
                    if (peer_rx_ != process::kInvalidObjId) {
                        const SimTime now = op_sim_time().value_or(SimTime{});
                        // The abort travels the link as the frame did, so the link's state when
                        // it is sent decides whether it arrives (finding K150). It is a remote
                        // interrupt and not a packet, so the carrier's own check does not see it.
                        if (!link_down_now()) (void)op_intrpt_schedule_remote(now + prop_delay_, kTrxAbort, peer_rx_);
                    }
                }
                start_next(0);
            }
            return;
        default: return;
    }
}

// ---- receiver ---------------------------------------------------------------------------------

const FsmDef& PtpReceiver::table() {
    static const FsmDef def = [] {
        FsmDef d;
        d.model = "eth_pt_rx";
        d.initial = "init";
        d.states = {
            {"init", true, "init", "", "read the channel data rate, register the busy statistic"},
            {"idle", false, "", "handle", "time the reception and deliver the frame"},
        };
        d.transitions = {{"init", "idle", "default", "", "tr_0"}, {"idle", "idle", "", "", "tr_1"}};
        d.attributes = {
            {"data rate", AttrValue{kRate100M}, "bits/sec", "channel 0 data rate", {}},
            {"ber", AttrValue{0.0}, "", "bit error probability of the attached link", {}},
            {"ecc threshold", AttrValue{0.0}, "", "highest tolerated fraction of bit errors", {}},
            {"transceiver", AttrValue{std::string("rx")}, "", "marks the module as a receiver", {}},
        };
        d.intrpts.begsim = true;
        d.doc = "Point-to-point receiver: busy statistic from first to last bit, error/ecc stages.";
        return d;
    }();
    return def;
}

void PtpReceiver::bind(Binder& b) {
    b.exec("init", &PtpReceiver::init_enter);
    b.exec("handle", &PtpReceiver::idle_exit);
}

void PtpReceiver::init_enter() {
    self_ = op_id_self().value_or(process::kInvalidObjId);
    const double rate = attr_dbl(self_, "data rate", kRate100M);
    ber_ = attr_dbl(self_, "ber", 0.0);
    ecc_threshold_ = attr_dbl(self_, "ecc threshold", 0.0);
    ch_.resize(channel_count_of(self_));
    for (std::size_t k = 0; k < ch_.size(); ++k) {
        Channel& c = ch_[k];
        c.rate = channel_rate(self_, process::ObjType::PtRxCh, k, rate);
        const int index = k == 0 ? OPC_STAT_INDEX_NONE : static_cast<int>(k);
        if (auto h = op_stat_reg(stat_name::kRxBusy, index, OPC_STAT_LOCAL)) c.busy_stat = *h;
        (void)op_stat_write(c.busy_stat, 0.0);
    }
}

void PtpReceiver::finish(std::size_t k) {
    Channel& c = ch_[k];
    c.done = Evhandle{};
    if (c.rx.empty()) return;
    const SimTime start = c.rx.front().start;
    packet::Packet pk = std::move(c.rx.front().pk);
    c.rx.pop_front();
    bool accept = true;
    if (ber_ > 0) {
        const std::uint64_t bits = pk.size_bits();
        const std::int64_t errors = netmodel::stages::sample_bit_errors(rng(), bits, ber_);
        accept = bits == 0 || static_cast<double>(errors) / static_cast<double>(bits) <= ecc_threshold_;
    }
    // `dpt_ecc.ps.c:31-33`: "Do not accept packets that were received when the node was
    // disabled" -- after the error draw, which `dpt_error` makes without reading the flag
    // (finding K152). The node's timeline is fixed before the run.
    const SimTime now = op_sim_time().value_or(SimTime{});
    if (accept && !module().network().node_up_throughout(module().node(), start, now)) accept = false;
    // The frame is delivered first and the falling edge of `busy` follows, so a module sees
    // the end-of-reception stream interrupt before the statistic interrupt.
    if (accept) {
        (void)op_pk_send(std::move(pk), static_cast<int>(k));
    } else {
        (void)op_pk_destroy(pk);
    }
    (void)op_stat_write(c.busy_stat, 0.0);
}

void PtpReceiver::idle_exit() {
    const process::Interrupt& in = intrpt();
    if (in.type == process::IntrptType::Stream) {
        auto pk = op_pk_get(in.strm);
        if (!pk) return;
        const std::size_t k =
            in.strm >= 0 && static_cast<std::size_t>(in.strm) < ch_.size() ? static_cast<std::size_t>(in.strm) : 0;
        Channel& c = ch_[k];
        const std::uint64_t bits = pk.value().size_bits();
        const SimTime now = op_sim_time().value_or(SimTime{});
        c.rx.push_back(Channel::Reception{std::move(*pk), now});
        (void)op_stat_write(c.busy_stat, 1.0);
        const int code = k == 0 ? kTrxRxDone : kTrxRxDoneChannelBase + static_cast<int>(k);
        // A frame a hub repeats was timed on its way into the hub (W49, above).
        // Its reception here then has no length, and the node-outage check in finish() (K152) is
        // a test of this one instant: the reference's kernel is given the same zero delay.
        const SimTime hold = fed_by_hub() ? SimTime{} : bit_time(bits, c.rate);
        if (auto ev = op_intrpt_schedule_self(now + hold, code)) c.done = *ev;
        return;
    }
    if (in.type == process::IntrptType::Self) {
        if (in.code == kTrxRxDone) finish(0);
        else if (in.code > kTrxRxDoneChannelBase && in.code < kTrxRxDoneChannelBase + static_cast<int>(ch_.size()))
            finish(static_cast<std::size_t>(in.code - kTrxRxDoneChannelBase));
        return;
    }
    if (in.type == process::IntrptType::Remote && in.code == kTrxAbort) {
        Channel& c = ch_[0];
        (void)op_ev_cancel_if_pending(c.done);
        c.done = Evhandle{};
        if (!c.rx.empty()) {
            packet::Packet pk = std::move(c.rx.front().pk);
            c.rx.pop_front();
            (void)op_pk_destroy(pk);
        }
        (void)op_stat_write(c.busy_stat, 0.0);
        return;
    }
}

void register_transceiver_models(process::ProcessModelRegistry& reg) {
    (void)reg.add<PtpTransmitter>("eth_pt_tx");
    (void)reg.add<PtpReceiver>("eth_pt_rx");
    reg.mark_kernel_transceiver("eth_pt_tx");  // finding K154: the reference's has no process
    reg.mark_kernel_transceiver("eth_pt_rx");
}

}  // namespace netlab::ethernet

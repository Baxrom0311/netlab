// An OpenFlow 1.3 switch datapath: the flow tables, the ports, and what a controller message does
// to them. The process models that put this in a simulated node are in datapath.hpp.
//
// Provenance: our own code, written against ONF TS-006 (OpenFlow 1.3.0, 25 June 2012).
//
// WHAT THIS DOES NOT DO, BY NAME RATHER THAN BY OMISSION
//
//   * NO GROUP TABLE and NO METER TABLE. Both are a table of their own (5.6, 5.7). A flow entry
//     naming either is refused with OFPBAC_BAD_OUT_GROUP / OFPMMFC_UNKNOWN_METER rather than
//     installed, and a packet reaching one is refused in the pipeline rather than forwarded,
//     because 5.10 makes a group action OVERRIDE an output action: ignoring it would forward the
//     packet where the controller said not to.
//   * NO PACKET BUFFERING. `n_buffers` is 0, every packet-in carries buffer_id =
//     OFP_NO_BUFFER, and a flow-mod or packet-out naming a buffer id is refused with
//     OFPBRC_BUFFER_UNKNOWN. A switch that reports zero buffers and then accepts a buffer id is
//     lying to its controller; reporting zero and refusing is consistent, and A.3.4.1's
//     "If the buffer_id is OFP_NO_BUFFER, no buffered packet is to be processed" makes the
//     no-buffer path the normal one.
//   * NO MULTIPART (statistics). A multipart request is answered with OFPBRC_BAD_MULTIPART rather
//     than with an empty reply, because an empty flow-stats reply is indistinguishable from a
//     switch with no flows and would make a controller believe a lie.
//   * NO AUXILIARY CONNECTIONS (6.3.6) and NO ROLE other than OFPCR_ROLE_EQUAL.
//   * The packet-in's `data` is NOT the packet's bytes. `packet::Packet::to_bytes` "fails with
//     not_serializable for [...] nested-packet fields", and an ethernet_v2 frame carrying a
//     datagram is exactly that, so a faithful byte image does not exist for most simulated
//     frames. `total_len` is the true length and `data` carries the serialisable prefix when
//     there is one, which is the honest answer; the simulated packet itself travels to the
//     controller process as a packet, because in this product the controller is inside the
//     simulation and a byte copy would be the lossy path, not the accurate one.
//
// DETERMINISM. Ordered containers throughout. Buffer ids, had there been buffers, and the xids
// the switch generates come from counters owned by the switch, never from an address or a hash;
// `tables` is a std::map so the pipeline's goto resolves in a fixed order and a flow dump would
// be in a fixed order too.
#ifndef NETLAB_OPENFLOW_SWITCH_HPP
#define NETLAB_OPENFLOW_SWITCH_HPP

#include <cstdint>
#include <map>
#include <optional>
#include <span>
#include <string>
#include <vector>

#include "netlab/openflow/channel.hpp"
#include "netlab/openflow/flow_table.hpp"
#include "netlab/openflow/messages.hpp"
#include "netlab/openflow/pipeline.hpp"
#include "netlab/packet/packet.hpp"

namespace netlab::openflow {

struct SwitchConfigAttrs {
    std::uint64_t datapath_id = 0;
    std::uint8_t table_count = 1;
    MissBehaviour miss = MissBehaviour::Drop;
    std::uint16_t miss_send_len = 128;  // OFPT_SET_CONFIG may change this (A.3.2)
    std::uint16_t config_flags = 0;     // OFPC_FRAG_* - stored and reported, nothing fragments here
};

struct SwitchCounters {
    std::uint64_t packets_in = 0;         // frames that entered the pipeline
    std::uint64_t packets_forwarded = 0;  // frames the pipeline sent out at least one port
    std::uint64_t packets_dropped = 0;    // table miss with MissBehaviour::Drop, or empty action set
    std::uint64_t packets_refused = 0;    // an instruction or action this switch does not implement
    std::uint64_t packet_ins = 0;
    std::uint64_t packet_outs = 0;
    std::uint64_t flow_mods = 0;
    std::uint64_t flow_mods_refused = 0;
    std::uint64_t flows_added = 0;
    std::uint64_t flows_replaced = 0;
    std::uint64_t flows_deleted = 0;
    std::uint64_t flow_removed_sent = 0;
    std::uint64_t ambiguous_lookups = 0;  // 5.3 leaves the choice undefined; this counts it
    std::uint64_t errors_sent = 0;
    std::uint64_t ingress_while_failed = 0;  // 6.3.2 fail-secure dropped a packet-in

    bool operator==(const SwitchCounters&) const = default;
};

// What the datapath wants done after handling something: messages for the controller, frames for
// ports. Returned rather than performed, so the whole datapath is testable without a kernel.
struct SwitchActions {
    std::vector<Message> to_controller;
    struct Egress {
        std::uint32_t port = 0;
        packet::Packet frame;
    };
    std::vector<Egress> out;
    std::vector<std::string> log;
};

// Materialises a simulated frame from the bytes an OFPT_PACKET_OUT carries, and serialises one
// back for an OFPT_PACKET_IN. This is an interface rather than a function in OfSwitch because
// building a packet needs a format registry, a packet-id generator and the current simulation
// time - all of them kernel things, and OfSwitch is deliberately free of the kernel so that the
// whole datapath can be tested without one. `of_datapath_v13` installs the real one; a test
// installs whatever it needs.
struct FrameCodec {
    virtual ~FrameCodec() = default;
    // The packet-out's `data` as an ethernet frame (A.4.2 calls it "Ethernet frame"). Returns
    // nothing when the bytes are not a frame this product can materialise, and then the
    // packet-out is refused by name rather than emitting a frame that is not the one asked for.
    virtual std::optional<packet::Packet> frame_from_bytes(std::span<const std::byte> data) = 0;
    // As much of the frame as can be serialised, for a packet-in's `data`. May be empty: see the
    // header comment on why a faithful byte image does not exist for most simulated frames.
    virtual std::vector<std::byte> frame_to_bytes(const packet::Packet& frame) = 0;
};

class OfSwitch final : public ControllerChannel::Handler {
  public:
    explicit OfSwitch(SwitchConfigAttrs cfg);

    // Installed by the process model; absent in a test that does not need frames.
    void set_frame_codec(FrameCodec* c) { frames_ = c; }

    // Set around a batch of controller messages so that a packet-out can put its egress frames
    // somewhere: `on_controller_message` returns only messages, and a packet-out produces frames.
    // The model sets it, drives the channel, and clears it; `OfSwitch` never owns it.
    void set_pending(SwitchActions* a) { pending_ = a; }

    // ---- configuration and ports ----
    const SwitchConfigAttrs& config() const { return cfg_; }
    const SwitchCounters& counters() const { return counters_; }
    std::map<std::uint8_t, FlowTable>& tables() { return tables_; }
    const std::map<std::uint8_t, FlowTable>& tables() const { return tables_; }
    const std::map<std::uint32_t, bool>& ports() const { return ports_; }
    // port_no -> blocked (a switch protocol outside OpenFlow, or a down link). 4.5 excludes a
    // blocked port from OFPP_FLOOD and NOT from OFPP_ALL.
    void add_port(std::uint32_t port_no, bool blocked = false);
    void set_port_blocked(std::uint32_t port_no, bool blocked);

    // 6.3.2. The datapath keeps working with no controller; what changes is that nothing is sent
    // to one. "In 'fail secure mode', the only change to switch behavior is that packets and
    // messages destined to the controllers are dropped. Flow entries should continue to expire
    // according to their timeouts".
    void set_connected(bool up) { connected_ = up; }
    bool connected() const { return connected_; }
    void set_fail_mode(FailMode m) { fail_mode_ = m; }
    FailMode fail_mode() const { return fail_mode_; }

    // ---- the data plane ----
    // One frame arriving on `in_port`. Runs the pipeline and returns the egress frames and any
    // packet-in. `now` is in nanoseconds, as everywhere in this module.
    SwitchActions ingress(const packet::Packet& frame, std::uint32_t in_port, TimeNs now);

    // Expire what has aged out and send the OFPT_FLOW_REMOVED each expiry asks for. Lazy by
    // design, like the flow table itself: the caller decides when, which is one scheduled event
    // for the switch rather than one per entry.
    SwitchActions sweep(TimeNs now);

    // ---- the control plane ----
    std::vector<Message> on_controller_message(const Message& m, TimeNs now,
                                               std::vector<std::string>& log) override;

    // The message a flow removal produces, or nothing when the entry did not ask for one
    // (OFPFF_SEND_FLOW_REM). Exposed because it is worth testing on its own.
    std::optional<Message> flow_removed_for(const Removal& r, TimeNs now);
    // A.4.1's packet-in for a pipeline result that reached OFPP_CONTROLLER.
    Message packet_in_for(const packet::Packet& frame, const PipelineContext& ctx,
                          const PipelineResult& res, std::uint16_t max_len);

  private:
    std::vector<Message> handle_flow_mod(const Message& m, const FlowMod& fm, TimeNs now,
                                         std::vector<std::string>& log);
    Message err(const Message& in, ErrType type, std::uint16_t code, std::string why);
    // Refuses a flow entry whose instructions this switch cannot execute, BEFORE installing it:
    // 5.9's "A switch may reject a flow entry if it is unable to execute the instructions
    // associated with the flow entry. In this case, the switch must return an unsupported flow
    // error". Returns the error type and code, or nothing when the entry is installable.
    struct Unsupported {
        ErrType type;
        std::uint16_t code;
        std::string why;
    };
    std::optional<Unsupported> unsupported(const std::vector<Instruction>& ins) const;

    SwitchConfigAttrs cfg_;
    SwitchCounters counters_;
    std::map<std::uint8_t, FlowTable> tables_;
    std::map<std::uint32_t, bool> ports_;
    bool connected_ = false;
    FailMode fail_mode_ = FailMode::Secure;
    FrameCodec* frames_ = nullptr;
    std::uint32_t next_xid_ = 0x80000000U;  // the switch's own half of the xid space
    SwitchActions* pending_ = nullptr;      // set while a controller message is being handled
};

}  // namespace netlab::openflow

#endif

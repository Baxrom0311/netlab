// The OpenFlow 1.3 pipeline: ingress -> flow table lookup -> instructions -> action set -> output.
//
// Provenance: our own code, written against ONF TS-006 (OpenFlow 1.3.0, 25 June 2012). Nothing
// here is derived from Open vSwitch or Ryu; their vectors are the codec's acceptance criterion
// and the codec is a layer below this one.
//
// WHAT THE SPECIFICATION FIXES, AND WHERE THIS FILE DEPARTS FROM THE OBVIOUS GUESS
//
// 1. TABLE-MISS IS A DROP BY DEFAULT, NOT A PACKET-IN. This is the classic bug and 5.4 is
//    unambiguous about it:
//
//      "The table-miss flow entry [...] does not exist by default in a flow table, the controller
//       may add it or remove it at any time"
//      "If the table-miss flow entry does not exist, by default packets unmatched by flow entries
//       are dropped (discarded). A switch configuration, for example using the OpenFlow
//       Configuration Protocol, may override this default and specify another behaviour."
//
//    OpenFlow 1.0 had a per-table miss configuration whose usual value sent the packet to the
//    controller, so a 1.0-shaped implementation sends a packet-in on a miss and a 1.3 one drops.
//    `MissBehaviour` is therefore CONFIGURED, its default is `Drop`, and a packet-in on a miss
//    happens only because the controller installed a priority-0 match-all entry whose instructions
//    output to OFPP_CONTROLLER - at which point the reason is OFPR_NO_MATCH (5.4, A.4.1).
//
// 2. INSTRUCTION ORDER IS FIXED BY THE SPECIFICATION, NOT BY THE WIRE (5.9):
//
//      "The instruction set associated with a flow entry contains a maximum of one instruction of
//       each type. The instructions of the set execute in the order specified by this above list."
//
//    Meter, Apply-Actions, Clear-Actions, Write-Actions, Write-Metadata, Goto-Table. So the
//    pipeline sorts by type and never trusts the order the instructions were decoded in - which is
//    the opposite of the encoder's rule, where replaying the wire order is what makes the round
//    trip exact. Both are right: the encoder reproduces a message, the pipeline executes a set.
//
// 3. THE ACTION SET IS A SET, THE ACTION LIST IS A LIST (A.2.4, 5.10, 5.11):
//
//      "For the Apply-Actions instruction, the actions field is treated as a list and the actions
//       are applied to the packet in-order. For the Write-Actions instruction, the actions field
//       is treated as a set."
//      "An action set contains a maximum of one action of each type. The set-field actions are
//       identified by their field types, therefore the action set contains a maximum of one
//       set-field action for each field type"
//      "The actions in an action set are applied in the order specified below, regardless of the
//       order that they were added to the set."
//
//    The eleven-step order of 5.10 is `kActionSetOrder`. Output is last, and
//
//      "If both an output action and a group action are specified in an action set, the output
//       action is ignored and the group action takes precedence. If no output action and no group
//       action were specified in an action set, the packet is dropped."
//
// 4. GOTO-TABLE CAN ONLY GO FORWARD (5.9): "The table-id must be greater than the current
//    table-id." That is the spec's own termination guarantee, so the pipeline needs no visit
//    counter to be sure it halts; a backward or equal goto is refused by name.
//
// DETERMINISM. Ordered containers only. The action set is a `std::map` keyed by
// (order-rank, action type, set-field field key), so two writes of the same action type collide
// exactly as the specification says and iteration is in the 5.10 order regardless of arrival.
// Nothing here is keyed on a pointer, an address or a hash.
//
// WHAT IS REFUSED RATHER THAN APPROXIMATED. A refusal names itself in `PipelineResult::refusal`
// and the packet is not forwarded. The honest list is in sim/docs/openflow.md section 8; in
// summary, every action that rewrites a header this simulator does not carry on its packets
// (MPLS and PBB push/pop, TTL copies and decrements) is refused, because silently forwarding a
// packet whose headers were supposed to change is worse than not forwarding it.
#ifndef NETLAB_OPENFLOW_PIPELINE_HPP
#define NETLAB_OPENFLOW_PIPELINE_HPP

#include <array>
#include <cstdint>
#include <map>
#include <string>
#include <vector>

#include "netlab/openflow/flow_table.hpp"
#include "netlab/openflow/messages.hpp"
#include "netlab/packet/packet.hpp"

namespace netlab::openflow {

// A.4.1: why a packet-in was sent.
enum class PacketInReason : std::uint8_t {
    NoMatch = 0,
    Action = 1,
    InvalidTtl = 2,
};
std::string_view to_string(PacketInReason r);

// 5.4's last sentence: the behaviour a switch configuration may put in place of the default.
// `Drop` is the specification's default and what a bare 1.3 switch does.
enum class MissBehaviour : std::uint8_t {
    Drop,         // 5.4 default
    Controller,   // what a switch configuration may select, and what OpenFlow 1.0 did
};
std::string_view to_string(MissBehaviour b);

// One resolved destination for a copy of the packet, in the order the pipeline produced it.
struct OutputTarget {
    std::uint32_t port = 0;      // a physical port number, or kPortController
    std::uint16_t max_len = 0;   // OFPCML_* - only meaningful for kPortController
    bool controller() const { return port == kPortController; }
};

enum class PipelineOutcome : std::uint8_t {
    Dropped,       // nothing output: a miss with MissBehaviour::Drop, or an empty action set
    Forwarded,     // at least one physical port
    ToController,  // every output was to OFPP_CONTROLLER
    Refused,       // an instruction or action this switch does not implement; `refusal` says which
};
std::string_view to_string(PipelineOutcome o);

struct PipelineResult {
    PipelineOutcome outcome = PipelineOutcome::Dropped;
    std::vector<OutputTarget> outputs;
    PacketInReason reason = PacketInReason::Action;
    std::uint64_t cookie = 0;            // of the entry that produced the result, 0 on a miss
    std::uint8_t last_table = 0;
    std::uint8_t tables_visited = 0;
    bool table_miss = false;             // the last table looked at had no matching entry
    bool ambiguous = false;              // some lookup hit two entries at the same priority
    std::uint32_t queue_id = 0;          // OFPAT_SET_QUEUE, 0 when none
    bool queue_set = false;
    std::uint64_t metadata = 0;          // after every Write-Metadata
    std::string refusal;                 // non-empty exactly when outcome == Refused

    bool forwarded_anywhere() const { return !outputs.empty(); }
};

// The packet's header as OXM values, plus the ingress port. Built from a simulated frame by
// `extract_fields`; `metadata` lives beside it because Write-Metadata writes a pipeline register
// that is matchable (OXM_OF_METADATA) but is not a header field.
struct PipelineContext {
    FlowTable::PacketFields fields;
    std::uint32_t in_port = 0;
    std::uint64_t byte_count = 0;
};

// The eleven-step action-set order of 5.10, flattened to a total order over action types.
// `action_set_rank` is its inverse, and that rank is the action set's primary sort key.
//
// Three of the eleven steps name more than one action type - step 2 is "pop: apply all tag pop
// actions", step 7 "decrement TTL", step 8 "set". Within such a step the specification fixes no
// order between the types, so each gets its own consecutive rank here: that respects every
// constraint the specification states and adds a total order where it states none, which is what
// determinism requires. The alternative, a shared rank, would leave the within-step order to the
// container and so to nothing the specification or this product controls.
inline constexpr std::array<ActionType, 14> kActionSetOrder{{
    ActionType::CopyTtlIn,                                              // 1  copy TTL inwards
    ActionType::PopVlan,   ActionType::PopMpls, ActionType::PopPbb,     // 2  pop
    ActionType::PushMpls,                                               // 3  push-MPLS
    ActionType::PushPbb,                                                // 4  push-PBB
    ActionType::PushVlan,                                               // 5  push-VLAN
    ActionType::CopyTtlOut,                                             // 6  copy TTL outwards
    ActionType::DecMplsTtl, ActionType::DecNwTtl,                       // 7  decrement TTL
    ActionType::SetField,  ActionType::SetMplsTtl, ActionType::SetNwTtl,// 8  set
    ActionType::SetQueue,                                               // 9  qos
    // 10 group and 11 output are resolved by `execute_action_set` after the set is applied, so
    // they are deliberately absent from the table rather than given a rank they would share.
}};
std::size_t action_set_rank(ActionType t);

// Reads an ethernet_v2 frame (and the IP datagram it encapsulates, when it does) into the OXM
// fields this simulator can see. The widths are the specification's: `oxm_field_width`.
//
// WHICH FIELDS ARE REACHABLE is a property of the simulator's packet model, not of the
// specification, and the honest answer is that it is the Ethernet header, the VLAN tag, and the
// IPv4 addresses, protocol and DSCP/ECN of an encapsulated `ip_dgram_v4`. A match on tcp_src or
// icmpv4_type cannot be satisfied here because those bytes do not exist on a simulated packet -
// `FlowTable::matches` already refuses a match naming a field the packet lacks, so such an entry
// never matches rather than matching wrongly. sim/docs/openflow.md section 8 names the list.
PipelineContext extract_fields(const packet::Packet& pk, std::uint32_t in_port);

// Puts one OXM value of the specification's width into a field map. Exposed because tests build
// contexts directly and because set-field writes through it.
void put_field(FlowTable::PacketFields& f, OxmField field, std::uint64_t value);
void put_field_bytes(FlowTable::PacketFields& f, OxmField field, std::vector<std::byte> value);

// How the pipeline is configured. Everything here is a switch property a controller cannot set:
// 5.4's "A switch configuration [...] may override this default".
struct PipelineConfig {
    MissBehaviour miss = MissBehaviour::Drop;
    // What a miss sends to the controller when `miss` is Controller. 128 is the value a real
    // switch is usually configured with; OFPCML_NO_BUFFER (0xffff) sends the whole packet.
    std::uint16_t miss_max_len = 128;
    std::uint8_t table_count = 1;
};

// Runs one packet through the tables. `tables` is keyed by table id - ordered, so a goto to a
// table that exists is found and one to a table that does not is refused by name. `ports` is the
// switch's physical ports with their blocked/link-down flag, which only the reserved output ports
// need; `run_pipeline` is the form for a switch with no ports yet, where every output to a
// physical port resolves to nothing.
PipelineResult run_pipeline_on(std::map<std::uint8_t, FlowTable>& tables, PipelineContext& ctx,
                               TimeNs now, const PipelineConfig& cfg,
                               const std::map<std::uint32_t, bool>& ports);
PipelineResult run_pipeline(std::map<std::uint8_t, FlowTable>& tables, PipelineContext& ctx,
                            TimeNs now, const PipelineConfig& cfg);

// Resolves a reserved output port against the switch's ports. `ports` is the ordered set of
// physical port numbers, with `blocked` naming those a switch protocol outside OpenFlow has
// blocked and those whose link is down - 4.5 excludes exactly those from OFPP_FLOOD and NOT from
// OFPP_ALL, which is the whole difference between the two.
std::vector<std::uint32_t> resolve_output(std::uint32_t port, std::uint32_t in_port,
                                          const std::map<std::uint32_t, bool>& ports);

}  // namespace netlab::openflow

#endif

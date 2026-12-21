#include "netlab/openflow/pipeline.hpp"

#include <algorithm>
#include <string_view>

namespace netlab::openflow {
namespace {

// The field names this simulator's own formats use. They are matched by NAME rather than by
// including ethernet's and IP's headers: the pipeline then links against netlab_packet alone and
// a node that carries some other layer-2 format is simply a node whose fields are absent, not a
// build dependency. The names come from sim/modules/ethernet/include/netlab/ethernet/formats.hpp
// (`eth_fd`) and sim/modules/ip/src/formats.cpp.
constexpr std::string_view kEthDst = "dst_addr";
constexpr std::string_view kEthSrc = "src_addr";
constexpr std::string_view kEthType = "type";
constexpr std::string_view kTagged = "tagged";
constexpr std::string_view kTagVid = "tag_vid";
constexpr std::string_view kTagPriority = "tag_priority";
constexpr std::string_view kIpFormat = "ip_dgram_v4";
constexpr std::string_view kIpSrc = "src_addr";
constexpr std::string_view kIpDst = "dest_addr";
constexpr std::string_view kIpProto = "protocol";
constexpr std::string_view kIpTos = "tos";

constexpr std::uint16_t kEtherTypeIpv4 = 0x0800;
constexpr std::uint16_t kEtherTypeVlan = 0x8100;
// A.2.3.7: the OFPVID_PRESENT bit a match sets to mean "this packet has a VLAN tag".
constexpr std::uint16_t kVlanPresent = 0x1000;

std::vector<std::byte> be_bytes(std::uint64_t v, std::size_t width) {
    std::vector<std::byte> out(width);
    for (std::size_t i = 0; i < width; ++i)
        out[width - 1 - i] = static_cast<std::byte>((v >> (8 * i)) & 0xffU);
    return out;
}

}  // namespace

std::string_view to_string(PacketInReason r) {
    switch (r) {
        case PacketInReason::NoMatch: return "OFPR_NO_MATCH";
        case PacketInReason::Action: return "OFPR_ACTION";
        case PacketInReason::InvalidTtl: return "OFPR_INVALID_TTL";
    }
    return "?";
}

std::string_view to_string(MissBehaviour b) {
    switch (b) {
        case MissBehaviour::Drop: return "drop";
        case MissBehaviour::Controller: return "controller";
    }
    return "?";
}

std::string_view to_string(PipelineOutcome o) {
    switch (o) {
        case PipelineOutcome::Dropped: return "dropped";
        case PipelineOutcome::Forwarded: return "forwarded";
        case PipelineOutcome::ToController: return "to-controller";
        case PipelineOutcome::Refused: return "refused";
    }
    return "?";
}

std::size_t action_set_rank(ActionType t) {
    for (std::size_t i = 0; i < kActionSetOrder.size(); ++i)
        if (kActionSetOrder[i] == t) return i;
    return kActionSetOrder.size();  // group and output: resolved after the set, never ranked
}

void put_field_bytes(FlowTable::PacketFields& f, OxmField field, std::vector<std::byte> value) {
    f[field] = std::move(value);
}

void put_field(FlowTable::PacketFields& f, OxmField field, std::uint64_t value) {
    f[field] = be_bytes(value, oxm_field_width(field));
}

PipelineContext extract_fields(const packet::Packet& pk, std::uint32_t in_port) {
    PipelineContext ctx;
    ctx.in_port = in_port;
    ctx.byte_count = pk.size_bits() / 8;
    put_field(ctx.fields, OxmField::InPort, in_port);
    // OXM_OF_IN_PHY_PORT: "In physical port in packet-in message" (A.2.3.7). This product has no
    // logical ports over physical ones, so the physical port IS the ingress port, which the
    // specification allows - it is only required to differ for a logical port.
    put_field(ctx.fields, OxmField::InPhyPort, in_port);

    const auto dst = pk.get_int(kEthDst);
    const auto src = pk.get_int(kEthSrc);
    if (!dst || !src) return ctx;  // not a frame this pipeline can see; the match set stays bare
    put_field(ctx.fields, OxmField::EthDst, static_cast<std::uint64_t>(*dst) & 0xffffffffffffULL);
    put_field(ctx.fields, OxmField::EthSrc, static_cast<std::uint64_t>(*src) & 0xffffffffffffULL);

    std::uint16_t eth_type = 0;
    if (const auto t = pk.get_int(kEthType); t) eth_type = static_cast<std::uint16_t>(*t);

    // 802.1Q. The simulator carries the tag as fields beside the frame rather than as bytes in
    // front of it, so `tagged` is what says a tag is present. OXM_OF_VLAN_VID carries the
    // OFPVID_PRESENT bit in the value, which is why the stored value is vid | 0x1000.
    if (const auto tagged = pk.get_int(kTagged); tagged && *tagged != 0) {
        std::uint64_t vid = 0;
        if (const auto v = pk.get_int(kTagVid); v) vid = static_cast<std::uint64_t>(*v) & 0x0fffU;
        put_field(ctx.fields, OxmField::VlanVid, vid | kVlanPresent);
        std::uint64_t pcp = 0;
        if (const auto p = pk.get_int(kTagPriority); p) pcp = static_cast<std::uint64_t>(*p) & 0x7U;
        put_field(ctx.fields, OxmField::VlanPcp, pcp);
        if (eth_type == 0) eth_type = kEtherTypeVlan;
    }
    put_field(ctx.fields, OxmField::EthType, eth_type);

    // The encapsulated datagram, when there is one and it is IPv4. Read by format name so this
    // module does not link against netlab_ip.
    const auto inner = pk.get_packet(std::string_view{"data"});
    const packet::Packet* ip = nullptr;
    packet::Packet held;
    if (inner) {
        held = *inner;
        if (held.format() && held.format()->name() == kIpFormat) ip = &held;
    }
    if (ip == nullptr) return ctx;

    // An IPv4 datagram inside a frame whose ethertype says otherwise is the frame's word against
    // the payload's. The frame wins: eth_type is what a controller matched on, and rewriting it
    // here would make a match on 0x0800 succeed for a frame that never claimed to carry IP.
    if (eth_type != kEtherTypeIpv4) return ctx;

    if (const auto a = ip->get_uint(kIpSrc); a) put_field(ctx.fields, OxmField::Ipv4Src, *a);
    if (const auto a = ip->get_uint(kIpDst); a) put_field(ctx.fields, OxmField::Ipv4Dst, *a);
    if (const auto p = ip->get_int(kIpProto); p)
        put_field(ctx.fields, OxmField::IpProto, static_cast<std::uint64_t>(*p) & 0xffU);
    if (const auto tos = ip->get_uint(kIpTos); tos) {
        // A.2.3.7 splits the traffic-class octet in two: OXM_OF_IP_DSCP is "IP DSCP (6 bits in
        // ToS field)" and OXM_OF_IP_ECN is "IP ECN (2 bits in ToS field)".
        put_field(ctx.fields, OxmField::IpDscp, (*tos >> 2) & 0x3fU);
        put_field(ctx.fields, OxmField::IpEcn, *tos & 0x3U);
    }
    return ctx;
}

std::vector<std::uint32_t> resolve_output(std::uint32_t port, std::uint32_t in_port,
                                          const std::map<std::uint32_t, bool>& ports) {
    std::vector<std::uint32_t> out;
    if (port == kPortInPort) {
        // "Send the packet out the input port. This reserved port must be explicitly used in
        // order to send back out of the input port." (4.5)
        if (ports.count(in_port) != 0) out.push_back(in_port);
        return out;
    }
    if (port == kPortFlood) {
        // "All physical ports in VLAN, except input port and those blocked or link down." (4.5)
        for (const auto& [p, blocked] : ports)
            if (p != in_port && !blocked) out.push_back(p);
        return out;
    }
    if (port == kPortAll) {
        // "All physical ports except input port." (4.5) - and NOT except blocked ones. The
        // difference from OFPP_FLOOD is exactly the blocked/link-down exclusion, so collapsing
        // the two would lose the only thing that distinguishes them.
        for (const auto& [p, blocked] : ports) {
            (void)blocked;
            if (p != in_port) out.push_back(p);
        }
        return out;
    }
    if (port == kPortController) {
        out.push_back(kPortController);
        return out;
    }
    // A physical port. One that does not exist produces nothing rather than an error: the
    // controller may have been told about a port that has since gone.
    if (ports.count(port) != 0) out.push_back(port);
    return out;
}

namespace {

// The action set of 5.10. Keyed so that iteration is the specification's order and so that a
// second write of the same type overwrites the first - "If an action of the given type exists in
// the current set, overwrite it, otherwise add it" (5.9, Write-Actions).
struct ActionSetKey {
    std::size_t rank;
    std::uint16_t type;
    std::uint32_t field_key;  // set-field: which field, so one per field type is kept
    bool operator<(const ActionSetKey& o) const {
        if (rank != o.rank) return rank < o.rank;
        if (type != o.type) return type < o.type;
        return field_key < o.field_key;
    }
};

ActionSetKey key_of(const Action& a) {
    ActionSetKey k{action_set_rank(a.type), static_cast<std::uint16_t>(a.type), 0};
    if (a.type == ActionType::SetField && a.field)
        k.field_key = (static_cast<std::uint32_t>(a.field->oxm_class) << 16) |
                      (static_cast<std::uint32_t>(a.field->field) << 1);
    return k;
}

using ActionSet = std::map<ActionSetKey, Action>;

// Applying one action to the packet's match fields. Returns a refusal string, empty on success.
// Only the actions whose effect this simulator's packet model can actually carry are applied;
// every other one is named. Forwarding a packet whose headers were supposed to change and did not
// is the failure mode this avoids.
std::string apply_one(const Action& a, PipelineContext& ctx, PipelineResult& r,
                      const std::map<std::uint32_t, bool>& ports, bool collect_output) {
    switch (a.type) {
        case ActionType::Output: {
            if (!collect_output) return {};
            if (a.port == kPortTable)
                return "OFPAT_OUTPUT to OFPP_TABLE: 4.5 permits that port in a packet-out only";
            if (a.port == kPortNormal)
                return "OFPAT_OUTPUT to OFPP_NORMAL: this switch is OpenFlow-only, not a hybrid "
                       "switch, so it has no normal L2/L3 pipeline to hand the packet to (5.1)";
            if (a.port == kPortLocal)
                return "OFPAT_OUTPUT to OFPP_LOCAL: this switch exposes no local port";
            if (a.port == kPortAny)
                return "OFPAT_OUTPUT to OFPP_ANY: a wildcard for queries, never an output (4.5)";
            for (const std::uint32_t p : resolve_output(a.port, ctx.in_port, ports))
                r.outputs.push_back(OutputTarget{p, a.max_len});
            return {};
        }
        case ActionType::SetField: {
            if (!a.field) return "OFPAT_SET_FIELD with no field";
            if (!a.field->basic())
                return "OFPAT_SET_FIELD on a non-basic OXM class: an experimenter field's "
                       "semantics are not ours to guess";
            const auto f = static_cast<OxmField>(a.field->field);
            if (!a.field->mask.empty())
                // A.2.5: "The value of the OXM_HASMASK bit must be zero".
                return "OFPAT_SET_FIELD with a mask: A.2.5 requires OXM_HASMASK to be zero";
            if (ctx.fields.find(f) == ctx.fields.end())
                // 6.4: setting a field the packet does not have is not defined; refusing says so.
                return std::string("OFPAT_SET_FIELD on ") + std::string(oxm_field_name(f)) +
                       ": the packet carries no such field";
            put_field_bytes(ctx.fields, f, a.field->value);
            return {};
        }
        case ActionType::SetQueue:
            r.queue_id = a.queue_id;
            r.queue_set = true;
            return {};
        case ActionType::Group:
            // Groups are a table of their own (5.6) and this round does not implement one. A
            // group action is refused rather than ignored, because 5.10 makes a group action take
            // precedence over output: ignoring it would forward where the controller said not to.
            return "OFPAT_GROUP: the group table is not implemented in this round, and 5.10 makes "
                   "a group action override output, so ignoring it would forward wrongly";
        case ActionType::PushVlan:
        case ActionType::PopVlan:
        case ActionType::PushMpls:
        case ActionType::PopMpls:
        case ActionType::PushPbb:
        case ActionType::PopPbb:
            return std::string(to_string(a.type)) +
                   ": this simulator's packets carry no tag stack to push onto or pop from";
        case ActionType::SetMplsTtl:
        case ActionType::DecMplsTtl:
        case ActionType::CopyTtlOut:
        case ActionType::CopyTtlIn:
            return std::string(to_string(a.type)) + ": there is no MPLS shim on these packets";
        case ActionType::SetNwTtl:
        case ActionType::DecNwTtl:
            // The TTL lives on the encapsulated datagram, which the pipeline does not rewrite:
            // it works on the extracted match fields, and TTL is not an OXM field in 1.3.
            return std::string(to_string(a.type)) +
                   ": the IPv4 TTL is not an OXM field in 1.3, so the pipeline cannot reach it";
        case ActionType::Experimenter:
            return "OFPAT_EXPERIMENTER: an experimenter action's semantics are not ours";
    }
    return "an action type this build does not know";
}

// 5.10 step 10/11: "If both an output action and a group action are specified in an action set,
// the output action is ignored and the group action takes precedence. If no output action and no
// group action were specified in an action set, the packet is dropped."
std::string execute_action_set(const ActionSet& set, PipelineContext& ctx, PipelineResult& r,
                               const std::map<std::uint32_t, bool>& ports) {
    for (const auto& [k, a] : set) {
        (void)k;
        if (a.type == ActionType::Output || a.type == ActionType::Group) continue;
        if (std::string why = apply_one(a, ctx, r, ports, false); !why.empty()) return why;
    }
    const Action* group = nullptr;
    const Action* output = nullptr;
    for (const auto& [k, a] : set) {
        (void)k;
        if (a.type == ActionType::Group) group = &a;
        if (a.type == ActionType::Output) output = &a;
    }
    if (group != nullptr) return apply_one(*group, ctx, r, ports, true);
    if (output != nullptr) return apply_one(*output, ctx, r, ports, true);
    return {};  // neither: the packet is dropped, which is the caller's default outcome
}

}  // namespace

PipelineResult run_pipeline(std::map<std::uint8_t, FlowTable>& tables, PipelineContext& ctx,
                            TimeNs now, const PipelineConfig& cfg) {
    static const std::map<std::uint32_t, bool> kNoPorts;
    return run_pipeline_on(tables, ctx, now, cfg, kNoPorts);
}

PipelineResult run_pipeline_on(std::map<std::uint8_t, FlowTable>& tables, PipelineContext& ctx,
                               TimeNs now, const PipelineConfig& cfg,
                               const std::map<std::uint32_t, bool>& ports) {
    PipelineResult r;
    ActionSet set;
    std::uint8_t table_id = 0;
    bool go_on = true;

    while (go_on) {
        go_on = false;
        r.last_table = table_id;
        ++r.tables_visited;
        const auto it = tables.find(table_id);
        if (it == tables.end()) {
            r.outcome = PipelineOutcome::Refused;
            r.refusal = "goto-table " + std::to_string(static_cast<unsigned>(table_id)) +
                        ": no such table on this switch";
            return r;
        }
        put_field(ctx.fields, OxmField::Metadata, r.metadata);
        const Lookup hit = it->second.lookup_and_count(ctx.fields, now, ctx.byte_count);
        if (hit.ambiguous) r.ambiguous = true;
        if (hit.entry == nullptr) {
            // 5.4. The table-miss flow entry does not exist, so the configured default applies.
            r.table_miss = true;
            r.reason = PacketInReason::NoMatch;
            // THE ACTION SET IS DISCARDED, and 5.1 is what settles it. Two different sentences
            // describe two different ways the pipeline stops:
            //
            //   "If the matching flow entry does not direct packets to another flow table,
            //    pipeline processing stops at this table. When pipeline processing stops, the
            //    packet is processed with its associated action set and usually forwarded"
            //
            //   "If a packet does not match a flow entry in a flow table, this is a table miss."
            //    ... "If the table-miss flow entry does not exist, by default packets unmatched by
            //    flow entries are dropped (discarded)." (5.4)
            //
            // So the action set executes when an ENTRY stopped the pipeline, and not when a MISS
            // did: a miss drops the packet. This mattered because an entry in table 0 may have
            // written an output into the set before a goto, and executing that set after a miss in
            // table 1 would forward a packet the specification says to discard. It is what this
            // function did until it was read back against 5.1 on 2026-12-21.
            set.clear();
            if (cfg.miss == MissBehaviour::Controller)
                r.outputs.push_back(OutputTarget{kPortController, cfg.miss_max_len});
            break;
        }
        r.cookie = hit.entry->cookie;
        r.table_miss = false;
        // A table-miss flow entry is an ordinary entry (5.4) - it is identified by matching
        // nothing at priority 0 - so a packet-in it produces must say OFPR_NO_MATCH rather than
        // OFPR_ACTION. "If the table-miss flow entry directly sends packets to the controller
        // using the CONTROLLER port, the packet-in reason must identify a table-miss (A.4.1)."
        r.reason = (hit.entry->priority == 0 && hit.entry->match.fields.empty())
                       ? PacketInReason::NoMatch
                       : PacketInReason::Action;

        // Instructions execute in the specification's order (5.9), not the decoded order. Copied
        // out by type so that the order is the spec's and a duplicate type is caught.
        const Instruction* by_type[7] = {};
        for (const Instruction& in : hit.entry->instructions) {
            const auto t = static_cast<std::size_t>(in.type);
            if (in.type == InstructionType::Experimenter) {
                r.outcome = PipelineOutcome::Refused;
                r.refusal = "OFPIT_EXPERIMENTER: an experimenter instruction's semantics are not ours";
                return r;
            }
            if (t >= 7) continue;
            if (by_type[t] != nullptr) {
                r.outcome = PipelineOutcome::Refused;
                r.refusal = "two " + std::string(to_string(in.type)) +
                            " instructions: 5.9 permits a maximum of one of each type";
                return r;
            }
            by_type[t] = &in;
        }

        if (by_type[static_cast<std::size_t>(InstructionType::Meter)] != nullptr) {
            r.outcome = PipelineOutcome::Refused;
            r.refusal = "OFPIT_METER: the meter table is not implemented in this round, and a "
                        "meter may drop the packet, so ignoring it would forward wrongly";
            return r;
        }
        if (const Instruction* in = by_type[static_cast<std::size_t>(InstructionType::ApplyActions)]) {
            // "the actions field is treated as a list and the actions are applied to the packet
            // in-order" (A.2.4) - so this one keeps the decoded order.
            for (const Action& a : in->actions) {
                if (std::string why = apply_one(a, ctx, r, ports, true); !why.empty()) {
                    r.outcome = PipelineOutcome::Refused;
                    r.refusal = std::move(why);
                    return r;
                }
            }
        }
        if (by_type[static_cast<std::size_t>(InstructionType::ClearActions)] != nullptr) set.clear();
        if (const Instruction* in = by_type[static_cast<std::size_t>(InstructionType::WriteActions)])
            for (const Action& a : in->actions) set[key_of(a)] = a;
        if (const Instruction* in = by_type[static_cast<std::size_t>(InstructionType::WriteMetadata)])
            // "new metadata = old metadata & ~mask | value & mask" (5.9).
            r.metadata = (r.metadata & ~in->metadata_mask) | (in->metadata & in->metadata_mask);
        if (const Instruction* in = by_type[static_cast<std::size_t>(InstructionType::GotoTable)]) {
            if (in->table_id <= table_id) {
                // "The table-id must be greater than the current table-id." (5.9) This is the
                // specification's own termination guarantee, so refusing it here is what lets the
                // loop above run without a visit counter.
                r.outcome = PipelineOutcome::Refused;
                r.refusal = "OFPIT_GOTO_TABLE to table " +
                            std::to_string(static_cast<unsigned>(in->table_id)) + " from table " +
                            std::to_string(static_cast<unsigned>(table_id)) +
                            ": 5.9 requires the target to be greater than the current table";
                return r;
            }
            table_id = in->table_id;
            go_on = true;
        }
    }

    // "When the instruction set of a flow entry does not contain a Goto-Table instruction,
    // pipeline processing stops and the actions in the action set of the packet are executed."
    if (std::string why = execute_action_set(set, ctx, r, ports); !why.empty()) {
        r.outcome = PipelineOutcome::Refused;
        r.refusal = std::move(why);
        return r;
    }

    if (r.outputs.empty()) {
        r.outcome = PipelineOutcome::Dropped;
    } else {
        const bool any_port = std::any_of(r.outputs.begin(), r.outputs.end(),
                                          [](const OutputTarget& t) { return !t.controller(); });
        r.outcome = any_port ? PipelineOutcome::Forwarded : PipelineOutcome::ToController;
    }
    return r;
}

}  // namespace netlab::openflow

#include "netlab/openflow/decode.hpp"

#include <utility>

namespace netlab::openflow {
namespace {

std::vector<std::byte> rest_of(Reader& r) {
    const auto s = r.take(r.remaining(), "body");
    return std::vector<std::byte>(s.begin(), s.end());
}

}  // namespace

std::string_view to_string(ActionType t) {
    switch (t) {
        case ActionType::Output: return "OFPAT_OUTPUT";
        case ActionType::CopyTtlOut: return "OFPAT_COPY_TTL_OUT";
        case ActionType::CopyTtlIn: return "OFPAT_COPY_TTL_IN";
        case ActionType::SetMplsTtl: return "OFPAT_SET_MPLS_TTL";
        case ActionType::DecMplsTtl: return "OFPAT_DEC_MPLS_TTL";
        case ActionType::PushVlan: return "OFPAT_PUSH_VLAN";
        case ActionType::PopVlan: return "OFPAT_POP_VLAN";
        case ActionType::PushMpls: return "OFPAT_PUSH_MPLS";
        case ActionType::PopMpls: return "OFPAT_POP_MPLS";
        case ActionType::SetQueue: return "OFPAT_SET_QUEUE";
        case ActionType::Group: return "OFPAT_GROUP";
        case ActionType::SetNwTtl: return "OFPAT_SET_NW_TTL";
        case ActionType::DecNwTtl: return "OFPAT_DEC_NW_TTL";
        case ActionType::SetField: return "OFPAT_SET_FIELD";
        case ActionType::PushPbb: return "OFPAT_PUSH_PBB";
        case ActionType::PopPbb: return "OFPAT_POP_PBB";
        case ActionType::Experimenter: return "OFPAT_EXPERIMENTER";
    }
    return "<unknown action>";
}

std::string_view to_string(InstructionType t) {
    switch (t) {
        case InstructionType::GotoTable: return "OFPIT_GOTO_TABLE";
        case InstructionType::WriteMetadata: return "OFPIT_WRITE_METADATA";
        case InstructionType::WriteActions: return "OFPIT_WRITE_ACTIONS";
        case InstructionType::ApplyActions: return "OFPIT_APPLY_ACTIONS";
        case InstructionType::ClearActions: return "OFPIT_CLEAR_ACTIONS";
        case InstructionType::Meter: return "OFPIT_METER";
        case InstructionType::Experimenter: return "OFPIT_EXPERIMENTER";
    }
    return "<unknown instruction>";
}

std::string_view to_string(FlowModCommand c) {
    switch (c) {
        case FlowModCommand::Add: return "OFPFC_ADD";
        case FlowModCommand::Modify: return "OFPFC_MODIFY";
        case FlowModCommand::ModifyStrict: return "OFPFC_MODIFY_STRICT";
        case FlowModCommand::Delete: return "OFPFC_DELETE";
        case FlowModCommand::DeleteStrict: return "OFPFC_DELETE_STRICT";
    }
    return "<unknown command>";
}

// ---- framing ---------------------------------------------------------------------------------

std::expected<Header, DecodeError> decode_header(std::span<const std::byte> bytes) {
    if (bytes.empty()) return std::unexpected(bad_len("OpenFlow message is empty"));
    if (bytes.size() < kHeaderSize) {
        return std::unexpected(bad_len("OpenFlow packet too short (only " + std::to_string(bytes.size()) +
                                       " bytes, header needs 8)"));
    }
    Reader r(bytes);
    Header h;
    h.version = r.u8("header.version");
    h.type = r.u8("header.type");
    h.length = r.u16("header.length");
    h.xid = r.u32("header.xid");
    if (!r.ok()) return std::unexpected(*r.error());
    if (h.length < kHeaderSize) {
        return std::unexpected(bad_len("header.length " + std::to_string(h.length) + " < 8"));
    }
    return h;
}

std::expected<Framing, DecodeError> frame(std::span<const std::byte> bytes) {
    auto h = decode_header(bytes);
    if (!h) return std::unexpected(h.error());
    if (h->length > bytes.size()) {
        return std::unexpected(bad_len("truncated to " + std::to_string(bytes.size()) + " bytes from " +
                                       std::to_string(h->length)));
    }
    Framing f;
    f.header = *h;
    f.message = bytes.subspan(0, h->length);
    f.trailing = bytes.size() - h->length;
    return f;
}

// ---- actions and instructions -----------------------------------------------------------------

namespace {

std::expected<Action, DecodeError> decode_action(Reader& r) {
    Action a;
    const std::size_t start = r.offset();
    const std::uint16_t type = r.u16("action.type");
    a.len = r.u16("action.len");
    if (!r.ok()) return std::unexpected(*r.error());
    a.type = static_cast<ActionType>(type);
    // Every action is at least its own 4-byte header, and the specification pads each to a
    // multiple of 8 (A.2.5).
    if (a.len < 8 || (a.len % 8) != 0) {
        return std::unexpected(DecodeError{ErrType::BadAction,
                                           static_cast<std::uint16_t>(BadActionCode::BadLen),
                                           std::string(to_string(a.type)) + " len " + std::to_string(a.len)});
    }
    Reader body = r.sub(static_cast<std::size_t>(a.len) - 4, "action body");
    if (!r.ok()) return std::unexpected(*r.error());

    switch (a.type) {
        case ActionType::Output:
            a.port = body.u32("output.port");
            a.max_len = body.u16("output.max_len");
            body.pad(6);
            break;
        case ActionType::SetMplsTtl:
        case ActionType::SetNwTtl:
            a.ttl = body.u8("ttl");
            body.pad(3);
            break;
        case ActionType::PushVlan:
        case ActionType::PushMpls:
        case ActionType::PopMpls:
        case ActionType::PushPbb:
            a.ethertype = body.u16("ethertype");
            body.pad(2);
            break;
        case ActionType::SetQueue:
            a.queue_id = body.u32("queue_id");
            break;
        case ActionType::Group:
            a.group_id = body.u32("group_id");
            break;
        case ActionType::SetField: {
            auto tlv = decode_oxm_tlv(body);
            if (!tlv) return std::unexpected(tlv.error());
            // A SET_FIELD's field may not carry a mask (A.2.5, OFPAT_SET_FIELD): setting a
            // partial field is what the push/pop actions are for.
            if (tlv->has_mask) {
                return std::unexpected(DecodeError{ErrType::BadAction,
                                                   static_cast<std::uint16_t>(BadActionCode::BadSetType),
                                                   "set_field carries a mask"});
            }
            a.field = std::move(*tlv);
            // "Exactly ((oxm_len + 4) + 7)/8*8 - (oxm_len + 4) (between 0 and 7) bytes of
            // all-zero bytes" (A.2.5). Consumed explicitly, because the exactness check below
            // would otherwise refuse every legitimate set_field - which is exactly what happened
            // when that check was first added.
            {
                const std::size_t oxm_len = 4 + a.field->value.size() + a.field->mask.size() +
                                            (a.field->oxm_class == OxmClass::Experimenter ? 4 : 0);
                const std::size_t padding = (8 - ((4 + oxm_len) % 8)) % 8;
                body.pad(padding);
                if (!body.ok()) return std::unexpected(*body.error());
            }
            break;
        }
        case ActionType::Experimenter:
            a.experimenter = body.u32("experimenter");
            a.body = rest_of(body);
            break;
        case ActionType::CopyTtlOut:
        case ActionType::CopyTtlIn:
        case ActionType::DecMplsTtl:
        case ActionType::PopVlan:
        case ActionType::DecNwTtl:
        case ActionType::PopPbb:
            body.pad(4);
            break;
        default:
            return std::unexpected(DecodeError{ErrType::BadAction,
                                               static_cast<std::uint16_t>(BadActionCode::BadType),
                                               "action type " + std::to_string(type)});
    }
    if (!body.ok()) return std::unexpected(*body.error());
    // The declared len must be the structure's own length and no more. Every action in this
    // specification has a fixed size, asserted by the specification itself - OFPAT_OUTPUT
    // "Length is 16" with OFP_ASSERT(sizeof(struct ofp_action_output) == 16), the rest
    // "Length is 8" - and OFPAT_SET_FIELD's padding is given by an exact formula (A.2.5). An
    // over-long len would leave bytes inside the action undecoded, which means two different wire
    // messages decoding to the same Action. That is the defect the round trip found: 8 bytes of
    // trailing content after a 16-byte OFPAT_OUTPUT declaring len 24 were silently dropped.
    // OFPAT_EXPERIMENTER is exempt by construction, because its body IS the remainder.
    if (!body.empty()) {
        return std::unexpected(DecodeError{
            ErrType::BadAction, static_cast<std::uint16_t>(BadActionCode::BadLen),
            std::string(to_string(a.type)) + " declares len " + std::to_string(a.len) + " but leaves " +
                std::to_string(body.remaining()) + " bytes undecoded"});
    }
    (void)start;
    return a;
}

}  // namespace

std::expected<std::vector<Action>, DecodeError> decode_actions(Reader& r) {
    std::vector<Action> out;
    while (!r.empty()) {
        auto a = decode_action(r);
        if (!a) return std::unexpected(a.error());
        out.push_back(std::move(*a));
    }
    if (!r.ok()) return std::unexpected(*r.error());
    return out;
}

std::expected<std::vector<Instruction>, DecodeError> decode_instructions(Reader& r) {
    std::vector<Instruction> out;
    while (!r.empty()) {
        Instruction ins;
        const std::uint16_t type = r.u16("instruction.type");
        ins.len = r.u16("instruction.len");
        if (!r.ok()) return std::unexpected(*r.error());
        ins.type = static_cast<InstructionType>(type);
        if (ins.len < 8 || (ins.len % 8) != 0) {
            return std::unexpected(DecodeError{ErrType::BadInstruction,
                                               static_cast<std::uint16_t>(BadInstructionCode::BadLen),
                                               std::string(to_string(ins.type)) + " len " +
                                                   std::to_string(ins.len)});
        }
        Reader body = r.sub(static_cast<std::size_t>(ins.len) - 4, "instruction body");
        if (!r.ok()) return std::unexpected(*r.error());
        switch (ins.type) {
            case InstructionType::GotoTable:
                ins.table_id = body.u8("goto.table_id");
                body.pad(3);
                break;
            case InstructionType::WriteMetadata:
                body.pad(4);
                ins.metadata = body.u64("metadata");
                ins.metadata_mask = body.u64("metadata_mask");
                break;
            case InstructionType::WriteActions:
            case InstructionType::ApplyActions:
            case InstructionType::ClearActions: {
                body.pad(4);
                if (!body.ok()) return std::unexpected(*body.error());
                auto acts = decode_actions(body);
                if (!acts) return std::unexpected(acts.error());
                // CLEAR_ACTIONS carries no action list (A.2.4): accepting one would let two
                // different messages decode alike.
                if (ins.type == InstructionType::ClearActions && !acts->empty()) {
                    return std::unexpected(DecodeError{
                        ErrType::BadInstruction, static_cast<std::uint16_t>(BadInstructionCode::BadLen),
                        "clear_actions carries " + std::to_string(acts->size()) + " actions"});
                }
                ins.actions = std::move(*acts);
                break;
            }
            case InstructionType::Meter:
                ins.meter_id = body.u32("meter_id");
                break;
            case InstructionType::Experimenter:
                ins.experimenter = body.u32("experimenter");
                ins.body = rest_of(body);
                break;
            default:
                return std::unexpected(DecodeError{
                    ErrType::BadInstruction, static_cast<std::uint16_t>(BadInstructionCode::UnknownInst),
                    "instruction type " + std::to_string(type)});
        }
        if (!body.ok()) return std::unexpected(*body.error());
        // As for actions: OFP_ASSERT fixes every instruction's size (goto_table 8, write_metadata
        // 24, meter 8; the action-carrying ones are bounded by their action list), so an
        // over-long len leaves bytes undecoded inside the instruction. OFPIT_EXPERIMENTER is
        // exempt by construction.
        if (!body.empty()) {
            return std::unexpected(DecodeError{
                ErrType::BadInstruction, static_cast<std::uint16_t>(BadInstructionCode::BadLen),
                std::string(to_string(ins.type)) + " declares len " + std::to_string(ins.len) +
                    " but leaves " + std::to_string(body.remaining()) + " bytes undecoded"});
        }
        out.push_back(std::move(ins));
    }
    if (!r.ok()) return std::unexpected(*r.error());
    return out;
}

// ---- bodies ------------------------------------------------------------------------------------

namespace {

std::expected<Body, DecodeError> decode_body(MsgType t, Reader& r) {
    switch (t) {
        case MsgType::Error: {
            ErrorMsg e;
            e.type = r.u16("error.type");
            e.code = r.u16("error.code");
            if (!r.ok()) return std::unexpected(*r.error());
            if (e.type == static_cast<std::uint16_t>(ErrType::Experimenter)) {
                e.experimenter = r.u32("error.experimenter");
                if (!r.ok()) return std::unexpected(*r.error());
            }
            e.data = rest_of(r);
            return Body{std::move(e)};
        }
        case MsgType::FeaturesReply: {
            SwitchFeatures f;
            f.datapath_id = r.u64("datapath_id");
            f.n_buffers = r.u32("n_buffers");
            f.n_tables = r.u8("n_tables");
            f.auxiliary_id = r.u8("auxiliary_id");
            r.pad(2);
            f.capabilities = r.u32("capabilities");
            r.pad(4);  // reserved
            if (!r.ok()) return std::unexpected(*r.error());
            return Body{f};
        }
        case MsgType::GetConfigReply:
        case MsgType::SetConfig: {
            SwitchConfig c;
            c.flags = r.u16("config.flags");
            c.miss_send_len = r.u16("miss_send_len");
            if (!r.ok()) return std::unexpected(*r.error());
            return Body{c};
        }
        case MsgType::PacketIn: {
            PacketIn p;
            p.buffer_id = r.u32("buffer_id");
            p.total_len = r.u16("total_len");
            p.reason = r.u8("reason");
            p.table_id = r.u8("table_id");
            p.cookie = r.u64("cookie");
            if (!r.ok()) return std::unexpected(*r.error());
            auto m = decode_match(r);
            if (!m) return std::unexpected(m.error());
            p.match = std::move(*m);
            r.pad(2);  // between the match and the frame (A.4.1)
            if (!r.ok()) return std::unexpected(*r.error());
            p.data = rest_of(r);
            return Body{std::move(p)};
        }
        case MsgType::FlowRemoved: {
            FlowRemoved f;
            f.cookie = r.u64("cookie");
            f.priority = r.u16("priority");
            f.reason = r.u8("reason");
            f.table_id = r.u8("table_id");
            f.duration_sec = r.u32("duration_sec");
            f.duration_nsec = r.u32("duration_nsec");
            f.idle_timeout = r.u16("idle_timeout");
            f.hard_timeout = r.u16("hard_timeout");
            f.packet_count = r.u64("packet_count");
            f.byte_count = r.u64("byte_count");
            if (!r.ok()) return std::unexpected(*r.error());
            auto m = decode_match(r);
            if (!m) return std::unexpected(m.error());
            f.match = std::move(*m);
            return Body{std::move(f)};
        }
        case MsgType::PacketOut: {
            PacketOut p;
            p.buffer_id = r.u32("buffer_id");
            p.in_port = r.u32("in_port");
            p.actions_len = r.u16("actions_len");
            r.pad(6);
            if (!r.ok()) return std::unexpected(*r.error());
            Reader acts = r.sub(p.actions_len, "packet_out actions");
            if (!r.ok()) return std::unexpected(*r.error());
            auto a = decode_actions(acts);
            if (!a) return std::unexpected(a.error());
            p.actions = std::move(*a);
            p.data = rest_of(r);
            // A buffered packet carries no frame of its own (A.3.7).
            if (p.buffer_id != kBufferNone && !p.data.empty()) {
                return std::unexpected(bad_request(BadRequestCode::BadLen,
                                                   "packet_out names buffer " + std::to_string(p.buffer_id) +
                                                       " and carries " + std::to_string(p.data.size()) +
                                                       " bytes of packet too"));
            }
            return Body{std::move(p)};
        }
        case MsgType::FlowMod: {
            FlowMod f;
            f.cookie = r.u64("cookie");
            f.cookie_mask = r.u64("cookie_mask");
            f.table_id = r.u8("table_id");
            const std::uint8_t command = r.u8("command");
            f.idle_timeout = r.u16("idle_timeout");
            f.hard_timeout = r.u16("hard_timeout");
            f.priority = r.u16("priority");
            f.buffer_id = r.u32("buffer_id");
            f.out_port = r.u32("out_port");
            f.out_group = r.u32("out_group");
            f.flags = r.u16("flags");
            r.pad(2);
            if (!r.ok()) return std::unexpected(*r.error());
            if (command > static_cast<std::uint8_t>(FlowModCommand::DeleteStrict)) {
                // OFPFMFC_BAD_COMMAND, whose own comment in A.4.4 is "Unsupported or unknown
                // command" - which is exactly this. It was the literal 1 until 2026-12-21, with a
                // comment calling 1 OFPFMFC_UNKNOWN; 1 is OFPFMFC_TABLE_FULL and OFPFMFC_UNKNOWN is
                // 0, so the code was wrong AND its comment named a third thing. Neither was visible
                // while `err_symbol` had no name table for this error type and printed the number.
                return std::unexpected(DecodeError{
                    ErrType::FlowModFailed, static_cast<std::uint16_t>(FlowModFailedCode::BadCommand),
                    "flow_mod command " + std::to_string(command)});
            }
            f.command = static_cast<FlowModCommand>(command);
            // table_id OFPTT_ALL is legal only for a delete (A.3.4.1).
            if (f.table_id == kTableAll && f.command != FlowModCommand::Delete &&
                f.command != FlowModCommand::DeleteStrict) {
                return std::unexpected(bad_request(BadRequestCode::BadTableId,
                                                   "OFPTT_ALL with " + std::string(to_string(f.command))));
            }
            auto m = decode_match(r);
            if (!m) return std::unexpected(m.error());
            f.match = std::move(*m);
            auto ins = decode_instructions(r);
            if (!ins) return std::unexpected(ins.error());
            f.instructions = std::move(*ins);
            return Body{std::move(f)};
        }
        case MsgType::GroupMod: {
            GroupMod g;
            g.command = r.u16("group.command");
            g.type = r.u8("group.type");
            r.pad(1);
            g.group_id = r.u32("group_id");
            if (!r.ok()) return std::unexpected(*r.error());
            while (!r.empty()) {
                GroupBucket b;
                b.len = r.u16("bucket.len");
                b.weight = r.u16("bucket.weight");
                b.watch_port = r.u32("watch_port");
                b.watch_group = r.u32("watch_group");
                r.pad(4);
                if (!r.ok()) return std::unexpected(*r.error());
                if (b.len < 16 || (b.len % 8) != 0) {
                    return std::unexpected(bad_len("bucket.len " + std::to_string(b.len)));
                }
                Reader acts = r.sub(static_cast<std::size_t>(b.len) - 16, "bucket actions");
                if (!r.ok()) return std::unexpected(*r.error());
                auto a = decode_actions(acts);
                if (!a) return std::unexpected(a.error());
                b.actions = std::move(*a);
                g.buckets.push_back(std::move(b));
            }
            return Body{std::move(g)};
        }
        case MsgType::PortMod: {
            PortMod p;
            p.port_no = r.u32("port_no");
            r.pad(4);
            const auto hw = r.take(6, "hw_addr");
            if (!r.ok()) return std::unexpected(*r.error());
            for (std::size_t i = 0; i < 6; ++i) p.hw_addr[i] = hw[i];
            r.pad(2);
            p.config = r.u32("config");
            p.mask = r.u32("mask");
            p.advertise = r.u32("advertise");
            r.pad(4);
            if (!r.ok()) return std::unexpected(*r.error());
            return Body{p};
        }
        case MsgType::PortStatus: {
            PortStatus p;
            p.reason = r.u8("port_status.reason");
            r.pad(7);
            p.desc.port_no = r.u32("port.port_no");
            r.pad(4);
            const auto hw = r.take(6, "port.hw_addr");
            if (!r.ok()) return std::unexpected(*r.error());
            for (std::size_t i = 0; i < 6; ++i) p.desc.hw_addr[i] = hw[i];
            r.pad(2);
            const auto nm = r.take(16, "port.name");
            if (!r.ok()) return std::unexpected(*r.error());
            for (std::size_t i = 0; i < 16; ++i)
                p.desc.name[i] = static_cast<char>(std::to_integer<unsigned char>(nm[i]));
            p.desc.config = r.u32("port.config");
            p.desc.state = r.u32("port.state");
            p.desc.curr = r.u32("port.curr");
            p.desc.advertised = r.u32("port.advertised");
            p.desc.supported = r.u32("port.supported");
            p.desc.peer = r.u32("port.peer");
            p.desc.curr_speed = r.u32("port.curr_speed");
            p.desc.max_speed = r.u32("port.max_speed");
            if (!r.ok()) return std::unexpected(*r.error());
            return Body{p};
        }
        case MsgType::TableMod: {
            TableMod t2;
            t2.table_id = r.u8("table_id");
            r.pad(3);
            t2.config = r.u32("config");
            if (!r.ok()) return std::unexpected(*r.error());
            return Body{t2};
        }
        case MsgType::MultipartRequest:
        case MsgType::MultipartReply: {
            Multipart m;
            m.mp_type = r.u16("multipart.type");
            m.flags = r.u16("multipart.flags");
            r.pad(4);
            if (!r.ok()) return std::unexpected(*r.error());
            m.body = rest_of(r);
            return Body{std::move(m)};
        }
        case MsgType::RoleRequest:
        case MsgType::RoleReply: {
            RoleMsg role;
            role.role = r.u32("role");
            r.pad(4);
            role.generation_id = r.u64("generation_id");
            if (!r.ok()) return std::unexpected(*r.error());
            return Body{role};
        }
        case MsgType::GetAsyncReply:
        case MsgType::SetAsync: {
            AsyncConfig a;
            for (auto& v : a.packet_in_mask) v = r.u32("packet_in_mask");
            for (auto& v : a.port_status_mask) v = r.u32("port_status_mask");
            for (auto& v : a.flow_removed_mask) v = r.u32("flow_removed_mask");
            if (!r.ok()) return std::unexpected(*r.error());
            return Body{a};
        }
        case MsgType::MeterMod: {
            MeterMod m;
            m.command = r.u16("meter.command");
            m.flags = r.u16("meter.flags");
            m.meter_id = r.u32("meter_id");
            if (!r.ok()) return std::unexpected(*r.error());
            // OFPMC_ADD/MODIFY/DELETE are 0..2 (A.3.4.4).
            if (m.command > 2) {
                return std::unexpected(DecodeError{ErrType::MeterModFailed,
                                                   static_cast<std::uint16_t>(MeterModFailedCode::BadCommand),
                                                   "meter command " + std::to_string(m.command)});
            }
            // ofp_meter_flags: OFPMF_KBPS, OFPMF_PKTPS, OFPMF_BURST, OFPMF_STATS are bits 0..3
            // (A.3.4.4). KBPS and PKTPS are the rate's units and are mutually exclusive, so both
            // at once is refused here.
            //
            // NEITHER set is NOT refused, and that is a measured decision rather than an
            // oversight. This decoder first refused it too, and ovs-0145 disagreed: that vector
            // carries flags 0x0000 and Open vSwitch reports OFPMMFC_BAD_BAND, having read past
            // the flags to the band. So a meter with no rate unit is a question for the switch's
            // meter table, not for the wire format, and refusing it here would have made this
            // decoder reject a message the reference accepts at this layer. ovs-0147 carries
            // KBPS|PKTPS together and both implementations refuse it.
            constexpr std::uint16_t kKbps = 1 << 0, kPktps = 1 << 1, kKnown = 0x000f;
            if ((m.flags & ~kKnown) != 0) {
                return std::unexpected(DecodeError{ErrType::MeterModFailed,
                                                   static_cast<std::uint16_t>(MeterModFailedCode::BadFlags),
                                                   "meter flags " + std::to_string(m.flags) +
                                                       " sets a bit above OFPMF_STATS"});
            }
            if ((m.flags & kKbps) != 0 && (m.flags & kPktps) != 0) {
                return std::unexpected(DecodeError{ErrType::MeterModFailed,
                                                   static_cast<std::uint16_t>(MeterModFailedCode::BadFlags),
                                                   "meter flags name both KBPS and PKTPS"});
            }
            while (!r.empty()) {
                MeterBand b;
                const std::uint16_t bt = r.u16("band.type");
                b.len = r.u16("band.len");
                if (!r.ok()) return std::unexpected(*r.error());
                b.type = static_cast<MeterBandType>(bt);
                if (b.len < 12 || (b.len % 8) != 0) {
                    return std::unexpected(DecodeError{ErrType::MeterModFailed,
                                                       static_cast<std::uint16_t>(MeterModFailedCode::BadBand),
                                                       "band.len " + std::to_string(b.len)});
                }
                Reader body = r.sub(static_cast<std::size_t>(b.len) - 4, "meter band");
                if (!r.ok()) return std::unexpected(*r.error());
                b.rate = body.u32("band.rate");
                b.burst_size = body.u32("band.burst_size");
                switch (b.type) {
                    case MeterBandType::Drop:
                        body.pad(4);
                        break;
                    case MeterBandType::DscpRemark:
                        b.prec_level = body.u8("prec_level");
                        body.pad(3);
                        break;
                    case MeterBandType::Experimenter:
                        b.experimenter = body.u32("band.experimenter");
                        break;
                    default:
                        return std::unexpected(DecodeError{
                            ErrType::MeterModFailed,
                            static_cast<std::uint16_t>(MeterModFailedCode::BadBand),
                            "band type " + std::to_string(bt)});
                }
                if (!body.ok()) return std::unexpected(*body.error());
                // OFP_ASSERT fixes every band at 16 bytes in this specification
                // (ofp_meter_band_drop, _dscp_remark and _experimenter all assert 16).
                if (!body.empty()) {
                    return std::unexpected(DecodeError{
                        ErrType::MeterModFailed,
                        static_cast<std::uint16_t>(MeterModFailedCode::BadBand),
                        "band declares len " + std::to_string(b.len) + " but leaves " +
                            std::to_string(body.remaining()) + " bytes undecoded"});
                }
                m.bands.push_back(b);
            }
            return Body{std::move(m)};
        }
        case MsgType::Experimenter: {
            Experimenter e;
            e.experimenter = r.u32("experimenter");
            e.exp_type = r.u32("exp_type");
            if (!r.ok()) return std::unexpected(*r.error());
            e.body = rest_of(r);
            return Body{std::move(e)};
        }
        case MsgType::Hello:
        case MsgType::EchoRequest:
        case MsgType::EchoReply:
        case MsgType::FeaturesRequest:
        case MsgType::GetConfigRequest:
        case MsgType::BarrierRequest:
        case MsgType::BarrierReply:
        case MsgType::GetAsyncRequest:
        case MsgType::QueueGetConfigRequest:
        case MsgType::QueueGetConfigReply: {
            Opaque o;
            o.body = rest_of(r);
            return Body{std::move(o)};
        }
    }
    return std::unexpected(bad_request(BadRequestCode::BadType, "message type"));
}

}  // namespace

std::expected<Message, DecodeError> decode(std::span<const std::byte> bytes, std::size_t* consumed) {
    auto f = frame(bytes);
    if (!f) return std::unexpected(f.error());
    if (consumed != nullptr) *consumed = f->header.length;

    // Version before type: a message from another version may reuse a type number for something
    // else, so decoding its body as 1.3 would be worse than refusing it.
    if (f->header.version != kVersion13) {
        return std::unexpected(bad_request(BadRequestCode::BadVersion,
                                           "version " + std::to_string(f->header.version) +
                                               ", this decoder is OpenFlow 1.3 (0x04) only"));
    }
    if (!is_known_type(f->header.type)) {
        return std::unexpected(bad_request(BadRequestCode::BadType,
                                           "message type " + std::to_string(f->header.type)));
    }

    Message m;
    m.header = f->header;
    m.type = static_cast<MsgType>(f->header.type);
    Reader r(f->message.subspan(kHeaderSize));
    auto body = decode_body(m.type, r);
    if (!body) return std::unexpected(body.error());
    // Nothing may be left over inside a message's own length: a body that stops short of it is a
    // length the sender and this decoder disagree about, and silence there is how a codec passes
    // a corpus while being wrong.
    if (!r.empty()) {
        return std::unexpected(bad_len(std::string(to_string(m.type)) + " body left " +
                                       std::to_string(r.remaining()) + " of " +
                                       std::to_string(f->message.size() - kHeaderSize) + " bytes undecoded"));
    }
    m.body = std::move(*body);
    return m;
}

}  // namespace netlab::openflow

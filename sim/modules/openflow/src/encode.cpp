#include "netlab/openflow/encode.hpp"

#include <algorithm>
#include <cassert>

namespace netlab::openflow {
namespace {

// A big-endian byte sink. Deliberately not a mirror of Reader: an encoder knows its own sizes, so
// the only thing worth helping with is the back-patching of a length field that is written before
// the content it measures is known.
class Writer {
  public:
    void u8(std::uint8_t v) { b_.push_back(static_cast<std::byte>(v)); }
    void u16(std::uint16_t v) {
        u8(static_cast<std::uint8_t>(v >> 8));
        u8(static_cast<std::uint8_t>(v & 0xff));
    }
    void u32(std::uint32_t v) {
        for (int i = 3; i >= 0; --i) u8(static_cast<std::uint8_t>((v >> (8 * i)) & 0xff));
    }
    void u64(std::uint64_t v) {
        for (int i = 7; i >= 0; --i) u8(static_cast<std::uint8_t>((v >> (8 * i)) & 0xff));
    }
    void bytes(std::span<const std::byte> s) { b_.insert(b_.end(), s.begin(), s.end()); }
    void bytes(const std::vector<std::byte>& s) { b_.insert(b_.end(), s.begin(), s.end()); }
    // Padding, always zero. See the header comment for why that is the specification's answer and
    // not merely the convenient one.
    void pad(std::size_t n) { b_.insert(b_.end(), n, std::byte{0}); }
    // Zero-fill to the next multiple of 8 measured from `from`.
    void align8(std::size_t from) { pad((8 - ((b_.size() - from) % 8)) % 8); }

    std::size_t size() const { return b_.size(); }
    std::vector<std::byte> take() { return std::move(b_); }

  private:
    std::vector<std::byte> b_;
};

void put_mac(Writer& w, const std::array<std::byte, 6>& a) {
    for (const std::byte x : a) w.u8(std::to_integer<std::uint8_t>(x));
}

}  // namespace

// ---- OXM ------------------------------------------------------------------------------------

std::vector<std::byte> encode_oxm_tlv(const OxmTlv& t) {
    Writer w;
    w.u16(static_cast<std::uint16_t>(t.oxm_class));
    // Unsigned throughout: `t.field << 1` promotes uint8_t to int, and ORing an unsigned literal
    // into it changes signedness. GCC accepts it; Clang's -Wsign-conversion does not, and Clang
    // is right - the whole expression is a bit pattern, not an arithmetic one.
    w.u8(static_cast<std::uint8_t>((static_cast<unsigned>(t.field) << 1U) |
                                   (t.has_mask ? 1U : 0U)));
    // oxm_length counts the payload, and for an experimenter class the 4-byte experimenter id is
    // counted inside it (A.2.3.4).
    std::size_t len = t.value.size() + t.mask.size();
    if (t.oxm_class == OxmClass::Experimenter) len += 4;
    w.u8(static_cast<std::uint8_t>(len & 0xffu));
    if (t.oxm_class == OxmClass::Experimenter) w.u32(t.experimenter);
    w.bytes(t.value);
    w.bytes(t.mask);
    return w.take();
}

std::uint16_t canonical_match_len(const Match& m) {
    std::size_t n = 4;
    for (const auto& [k, t] : m.fields) {
        n += 4 + t.value.size() + t.mask.size();
        if (t.oxm_class == OxmClass::Experimenter) n += 4;
    }
    return static_cast<std::uint16_t>(n);
}

bool canonical_order_is_safe(const Match& m) {
    for (const auto& [k, t] : m.fields)
        if (!t.basic()) return false;
    return true;
}

std::vector<std::byte> encode_match(const Match& m, OxmOrder order) {
    Writer w;
    w.u16(m.type);
    w.u16(canonical_match_len(m));

    // Order. AsDecoded replays Match::wire_order, which is what makes the round trip exact and
    // what keeps the prerequisite rule of A.2.3.6 satisfied without this encoder having to know
    // the prerequisite table. Canonical walks Match::fields, which is ascending
    // (class, field, has_mask) - but only when every field is basic, because a member class sets
    // its own prerequisites and this encoder does not know them.
    const bool replay = order == OxmOrder::AsDecoded || !canonical_order_is_safe(m);
    if (replay && m.wire_order.size() == m.fields.size()) {
        for (const std::uint32_t key : m.wire_order) {
            const auto it = m.fields.find(key);
            if (it != m.fields.end()) w.bytes(encode_oxm_tlv(it->second));
        }
    } else {
        for (const auto& [k, t] : m.fields) w.bytes(encode_oxm_tlv(t));
    }
    // "Exactly ((length + 7)/8*8 - length) (between 0 and 7) bytes of all-zero bytes" (A.2.3.1).
    w.align8(0);
    return w.take();
}

// ---- actions ----------------------------------------------------------------------------------

std::uint16_t canonical_action_len(const Action& a) {
    switch (a.type) {
        case ActionType::Output: return 16;
        case ActionType::SetQueue:
        case ActionType::Group: return 8;
        case ActionType::SetMplsTtl:
        case ActionType::SetNwTtl: return 8;
        case ActionType::PushVlan:
        case ActionType::PushMpls:
        case ActionType::PopMpls:
        case ActionType::PushPbb: return 8;
        case ActionType::CopyTtlOut:
        case ActionType::CopyTtlIn:
        case ActionType::DecMplsTtl:
        case ActionType::PopVlan:
        case ActionType::DecNwTtl:
        case ActionType::PopPbb: return 8;
        case ActionType::SetField: {
            // "Length is padded to 64 bits", the padding being "Exactly ((oxm_len + 4) + 7)/8*8 -
            // (oxm_len + 4) (between 0 and 7) bytes of all-zero bytes" (A.2.5).
            std::size_t oxm = 4;
            if (a.field) {
                oxm += a.field->value.size() + a.field->mask.size();
                if (a.field->oxm_class == OxmClass::Experimenter) oxm += 4;
            }
            const std::size_t n = 4 + oxm;
            return static_cast<std::uint16_t>((n + 7) / 8 * 8);
        }
        case ActionType::Experimenter:
            return static_cast<std::uint16_t>(8 + a.body.size());
    }
    return 8;
}

std::vector<std::byte> encode_action(const Action& a) {
    Writer w;
    const std::uint16_t len = canonical_action_len(a);
    w.u16(static_cast<std::uint16_t>(a.type));
    w.u16(len);
    switch (a.type) {
        case ActionType::Output:
            w.u32(a.port);
            w.u16(a.max_len);
            w.pad(6);
            break;
        case ActionType::SetMplsTtl:
        case ActionType::SetNwTtl:
            w.u8(a.ttl);
            w.pad(3);
            break;
        case ActionType::PushVlan:
        case ActionType::PushMpls:
        case ActionType::PopMpls:
        case ActionType::PushPbb:
            w.u16(a.ethertype);
            w.pad(2);
            break;
        case ActionType::SetQueue:
            w.u32(a.queue_id);
            break;
        case ActionType::Group:
            w.u32(a.group_id);
            break;
        case ActionType::SetField:
            if (a.field) w.bytes(encode_oxm_tlv(*a.field));
            w.align8(0);
            break;
        case ActionType::Experimenter:
            w.u32(a.experimenter);
            w.bytes(a.body);
            break;
        case ActionType::CopyTtlOut:
        case ActionType::CopyTtlIn:
        case ActionType::DecMplsTtl:
        case ActionType::PopVlan:
        case ActionType::DecNwTtl:
        case ActionType::PopPbb:
            w.pad(4);
            break;
    }
    return w.take();
}

// ---- instructions -------------------------------------------------------------------------------

std::uint16_t canonical_instruction_len(const Instruction& i) {
    switch (i.type) {
        case InstructionType::GotoTable:
        case InstructionType::Meter:
        case InstructionType::ClearActions: return 8;
        case InstructionType::WriteMetadata: return 24;
        case InstructionType::WriteActions:
        case InstructionType::ApplyActions: {
            std::size_t n = 8;
            for (const Action& a : i.actions) n += canonical_action_len(a);
            return static_cast<std::uint16_t>(n);
        }
        case InstructionType::Experimenter:
            return static_cast<std::uint16_t>(8 + i.body.size());
    }
    return 8;
}

std::vector<std::byte> encode_instruction(const Instruction& i, OxmOrder) {
    Writer w;
    w.u16(static_cast<std::uint16_t>(i.type));
    w.u16(canonical_instruction_len(i));
    switch (i.type) {
        case InstructionType::GotoTable:
            w.u8(i.table_id);
            w.pad(3);
            break;
        case InstructionType::WriteMetadata:
            w.pad(4);
            w.u64(i.metadata);
            w.u64(i.metadata_mask);
            break;
        case InstructionType::WriteActions:
        case InstructionType::ApplyActions:
        case InstructionType::ClearActions:
            w.pad(4);
            // Apply-Actions is "treated as a list and the actions are applied to the packet
            // in-order" (A.2.4), so the order is semantically load-bearing and is preserved.
            // Write-Actions is "treated as a set", but it is still preserved: an encoder has no
            // reason to disturb bytes it was given, and reordering would cost the round trip.
            for (const Action& a : i.actions) w.bytes(encode_action(a));
            break;
        case InstructionType::Meter:
            w.u32(i.meter_id);
            break;
        case InstructionType::Experimenter:
            w.u32(i.experimenter);
            w.bytes(i.body);
            break;
    }
    return w.take();
}

// ---- bodies ---------------------------------------------------------------------------------

namespace {

void encode_body(const Message& m, Writer& w, OxmOrder order) {
    if (const auto* err = m.get<ErrorMsg>()) {
        w.u16(err->type);
        w.u16(err->code);
        if (err->type == static_cast<std::uint16_t>(ErrType::Experimenter)) w.u32(err->experimenter);
        w.bytes(err->data);
    } else if (const auto* ftr = m.get<SwitchFeatures>()) {
        w.u64(ftr->datapath_id);
        w.u32(ftr->n_buffers);
        w.u8(ftr->n_tables);
        w.u8(ftr->auxiliary_id);
        w.pad(2);
        w.u32(ftr->capabilities);
        w.pad(4);  // reserved
    } else if (const auto* cfg = m.get<SwitchConfig>()) {
        w.u16(cfg->flags);
        w.u16(cfg->miss_send_len);
    } else if (const auto* pin = m.get<PacketIn>()) {
        w.u32(pin->buffer_id);
        w.u16(pin->total_len);
        w.u8(pin->reason);
        w.u8(pin->table_id);
        w.u64(pin->cookie);
        w.bytes(encode_match(pin->match, order));
        w.pad(2);
        w.bytes(pin->data);
    } else if (const auto* frm = m.get<FlowRemoved>()) {
        w.u64(frm->cookie);
        w.u16(frm->priority);
        w.u8(frm->reason);
        w.u8(frm->table_id);
        w.u32(frm->duration_sec);
        w.u32(frm->duration_nsec);
        w.u16(frm->idle_timeout);
        w.u16(frm->hard_timeout);
        w.u64(frm->packet_count);
        w.u64(frm->byte_count);
        w.bytes(encode_match(frm->match, order));
    } else if (const auto* pout = m.get<PacketOut>()) {
        w.u32(pout->buffer_id);
        w.u32(pout->in_port);
        std::size_t alen = 0;
        for (const Action& a : pout->actions) alen += canonical_action_len(a);
        w.u16(static_cast<std::uint16_t>(alen));
        w.pad(6);
        for (const Action& a : pout->actions) w.bytes(encode_action(a));
        w.bytes(pout->data);
    } else if (const auto* fmod = m.get<FlowMod>()) {
        w.u64(fmod->cookie);
        w.u64(fmod->cookie_mask);
        w.u8(fmod->table_id);
        w.u8(static_cast<std::uint8_t>(fmod->command));
        w.u16(fmod->idle_timeout);
        w.u16(fmod->hard_timeout);
        w.u16(fmod->priority);
        w.u32(fmod->buffer_id);
        w.u32(fmod->out_port);
        w.u32(fmod->out_group);
        w.u16(fmod->flags);
        w.pad(2);
        w.bytes(encode_match(fmod->match, order));
        for (const Instruction& i : fmod->instructions) w.bytes(encode_instruction(i, order));
    } else if (const auto* grp = m.get<GroupMod>()) {
        w.u16(grp->command);
        w.u8(grp->type);
        w.pad(1);
        w.u32(grp->group_id);
        for (const GroupBucket& b : grp->buckets) {
            std::size_t blen = 16;
            for (const Action& a : b.actions) blen += canonical_action_len(a);
            w.u16(static_cast<std::uint16_t>(blen));
            w.u16(b.weight);
            w.u32(b.watch_port);
            w.u32(b.watch_group);
            w.pad(4);
            for (const Action& a : b.actions) w.bytes(encode_action(a));
        }
    } else if (const auto* pmod = m.get<PortMod>()) {
        w.u32(pmod->port_no);
        w.pad(4);
        put_mac(w, pmod->hw_addr);
        w.pad(2);
        w.u32(pmod->config);
        w.u32(pmod->mask);
        w.u32(pmod->advertise);
        w.pad(4);
    } else if (const auto* pst = m.get<PortStatus>()) {
        w.u8(pst->reason);
        w.pad(7);
        w.u32(pst->desc.port_no);
        w.pad(4);
        put_mac(w, pst->desc.hw_addr);
        w.pad(2);
        for (const char c : pst->desc.name) w.u8(static_cast<std::uint8_t>(c));
        w.u32(pst->desc.config);
        w.u32(pst->desc.state);
        w.u32(pst->desc.curr);
        w.u32(pst->desc.advertised);
        w.u32(pst->desc.supported);
        w.u32(pst->desc.peer);
        w.u32(pst->desc.curr_speed);
        w.u32(pst->desc.max_speed);
    } else if (const auto* tmod = m.get<TableMod>()) {
        w.u8(tmod->table_id);
        w.pad(3);
        w.u32(tmod->config);
    } else if (const auto* mp = m.get<Multipart>()) {
        w.u16(mp->mp_type);
        w.u16(mp->flags);
        w.pad(4);
        w.bytes(mp->body);
    } else if (const auto* role = m.get<RoleMsg>()) {
        w.u32(role->role);
        w.pad(4);
        w.u64(role->generation_id);
    } else if (const auto* async = m.get<AsyncConfig>()) {
        for (const std::uint32_t v : async->packet_in_mask) w.u32(v);
        for (const std::uint32_t v : async->port_status_mask) w.u32(v);
        for (const std::uint32_t v : async->flow_removed_mask) w.u32(v);
    } else if (const auto* mm = m.get<MeterMod>()) {
        w.u16(mm->command);
        w.u16(mm->flags);
        w.u32(mm->meter_id);
        for (const MeterBand& b : mm->bands) {
            w.u16(static_cast<std::uint16_t>(b.type));
            w.u16(16);  // every band in this specification is 16 bytes
            w.u32(b.rate);
            w.u32(b.burst_size);
            switch (b.type) {
                case MeterBandType::Drop: w.pad(4); break;
                case MeterBandType::DscpRemark:
                    w.u8(b.prec_level);
                    w.pad(3);
                    break;
                case MeterBandType::Experimenter: w.u32(b.experimenter); break;
            }
        }
    } else if (const auto* xpr = m.get<Experimenter>()) {
        w.u32(xpr->experimenter);
        w.u32(xpr->exp_type);
        w.bytes(xpr->body);
    } else if (const auto* opq = m.get<Opaque>()) {
        w.bytes(opq->body);
    }
}

}  // namespace

std::vector<std::byte> encode(const Message& m, OxmOrder order) {
    Writer body;
    encode_body(m, body, order);
    const std::vector<std::byte> b = body.take();

    Writer w;
    w.u8(kVersion13);
    w.u8(static_cast<std::uint8_t>(m.type));
    w.u16(static_cast<std::uint16_t>(kHeaderSize + b.size()));
    w.u32(m.header.xid);
    w.bytes(b);
    return w.take();
}

}  // namespace netlab::openflow

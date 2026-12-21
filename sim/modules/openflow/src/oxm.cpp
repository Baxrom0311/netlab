#include <array>
#include <utility>

#include "netlab/openflow/decode.hpp"

namespace netlab::openflow {
namespace {

struct FieldInfo {
    std::string_view name;
    std::size_t width;
    bool maskable;
};

// A.2.3.7, table 12. The names are the ones ovs-ofctl and Ryu both print, which is what makes
// the two corpora comparable field by field.
constexpr std::array<FieldInfo, 40> kFields{{
    {"in_port", 4, false},      {"in_phy_port", 4, false},  {"metadata", 8, true},
    {"eth_dst", 6, true},       {"eth_src", 6, true},       {"eth_type", 2, false},
    {"vlan_vid", 2, true},      {"vlan_pcp", 1, false},     {"ip_dscp", 1, false},
    {"ip_ecn", 1, false},       {"ip_proto", 1, false},     {"ipv4_src", 4, true},
    {"ipv4_dst", 4, true},      {"tcp_src", 2, false},      {"tcp_dst", 2, false},
    {"udp_src", 2, false},      {"udp_dst", 2, false},      {"sctp_src", 2, false},
    {"sctp_dst", 2, false},     {"icmpv4_type", 1, false},  {"icmpv4_code", 1, false},
    {"arp_op", 2, false},       {"arp_spa", 4, true},       {"arp_tpa", 4, true},
    {"arp_sha", 6, true},       {"arp_tha", 6, true},       {"ipv6_src", 16, true},
    {"ipv6_dst", 16, true},     {"ipv6_flabel", 4, true},   {"icmpv6_type", 1, false},
    {"icmpv6_code", 1, false},  {"ipv6_nd_target", 16, false}, {"ipv6_nd_sll", 6, false},
    {"ipv6_nd_tll", 6, false},  {"mpls_label", 4, false},   {"mpls_tc", 1, false},
    {"mpls_bos", 1, false},     {"pbb_isid", 3, true},      {"tunnel_id", 8, true},
    {"ipv6_exthdr", 2, true},
}};

}  // namespace

std::string_view oxm_field_name(OxmField f) {
    const auto i = static_cast<std::size_t>(f);
    return i < kFields.size() ? kFields[i].name : std::string_view{};
}

std::size_t oxm_field_width(OxmField f) {
    const auto i = static_cast<std::size_t>(f);
    return i < kFields.size() ? kFields[i].width : 0;
}

bool oxm_field_is_maskable(OxmField f) {
    const auto i = static_cast<std::size_t>(f);
    return i < kFields.size() && kFields[i].maskable;
}

std::string_view OxmTlv::name() const {
    if (!basic()) return {};
    return oxm_field_name(static_cast<OxmField>(field));
}

std::uint64_t OxmTlv::as_u64() const {
    std::uint64_t v = 0;
    if (value.size() > 8) return 0;  // addresses are compared as bytes, not as integers
    for (const std::byte b : value) v = (v << 8) | std::to_integer<std::uint8_t>(b);
    return v;
}

std::uint64_t OxmTlv::mask_as_u64() const {
    std::uint64_t v = 0;
    if (mask.size() > 8) return 0;
    for (const std::byte b : mask) v = (v << 8) | std::to_integer<std::uint8_t>(b);
    return v;
}

namespace {
std::uint32_t tlv_key(const OxmTlv& t) {
    return (static_cast<std::uint32_t>(t.oxm_class) << 16) | (static_cast<std::uint32_t>(t.field) << 1) |
           (t.has_mask ? 1u : 0u);
}
}  // namespace

const OxmTlv* Match::find(OxmField f) const {
    for (const auto& [k, v] : fields)
        if (v.basic() && v.field == static_cast<std::uint8_t>(f)) return &v;
    return nullptr;
}

std::vector<OxmTlv> Match::in_wire_order() const {
    std::vector<OxmTlv> out;
    out.reserve(wire_order.size());
    for (const std::uint32_t k : wire_order) {
        const auto it = fields.find(k);
        if (it != fields.end()) out.push_back(it->second);
    }
    return out;
}

// ---- TLV decode -----------------------------------------------------------------------------

std::expected<OxmTlv, DecodeError> decode_oxm_tlv(Reader& r) {
    OxmTlv t;
    const std::uint16_t cls = r.u16("oxm_class");
    const std::uint8_t field_and_mask = r.u8("oxm_field|has_mask");
    const std::uint8_t len = r.u8("oxm_length");
    if (!r.ok()) return std::unexpected(*r.error());

    t.oxm_class = static_cast<OxmClass>(cls);
    t.field = static_cast<std::uint8_t>(field_and_mask >> 1);
    t.has_mask = (field_and_mask & 1u) != 0;

    std::size_t payload = len;
    if (t.oxm_class == OxmClass::Experimenter) {
        // The experimenter id is counted inside oxm_length (A.2.3.4).
        if (payload < 4) {
            return std::unexpected(DecodeError{ErrType::BadMatch,
                                               static_cast<std::uint16_t>(BadMatchCode::BadLen),
                                               "experimenter oxm shorter than its experimenter id"});
        }
        t.experimenter = r.u32("oxm_experimenter");
        payload -= 4;
        if (!r.ok()) return std::unexpected(*r.error());
    } else if (t.basic()) {
        // A standard field's length is fixed by the specification, doubled when masked. Checking
        // it here is what stops a crafted length walking the cursor through the rest of the match.
        const auto f = static_cast<OxmField>(t.field);
        const std::size_t w = oxm_field_width(f);
        if (w == 0) {
            return std::unexpected(DecodeError{ErrType::BadMatch,
                                               static_cast<std::uint16_t>(BadMatchCode::BadField),
                                               "oxm_field " + std::to_string(t.field) +
                                                   " is not a basic field in OpenFlow 1.3"});
        }
        if (t.has_mask && !oxm_field_is_maskable(f)) {
            return std::unexpected(DecodeError{ErrType::BadMatch,
                                               static_cast<std::uint16_t>(BadMatchCode::BadMask),
                                               std::string(oxm_field_name(f)) + " is not maskable"});
        }
        const std::size_t want = t.has_mask ? w * 2 : w;
        if (payload != want) {
            return std::unexpected(DecodeError{
                ErrType::BadMatch, static_cast<std::uint16_t>(BadMatchCode::BadLen),
                std::string(oxm_field_name(f)) + " oxm_length " + std::to_string(len) + ", want " +
                    std::to_string(want)});
        }
    }

    const std::size_t half = t.has_mask ? payload / 2 : payload;
    const auto value = r.take(half, "oxm value");
    if (!r.ok()) return std::unexpected(*r.error());
    t.value.assign(value.begin(), value.end());
    if (t.has_mask) {
        const auto mask = r.take(payload - half, "oxm mask");
        if (!r.ok()) return std::unexpected(*r.error());
        t.mask.assign(mask.begin(), mask.end());
    }
    return t;
}

std::expected<Match, DecodeError> decode_match(Reader& r) {
    Match m;
    const std::size_t start = r.offset();
    m.type = r.u16("match.type");
    const std::uint16_t length = r.u16("match.length");
    m.length = length;
    if (!r.ok()) return std::unexpected(*r.error());
    // ofp_match.length counts the 4-byte type/length header itself (A.2.3.1).
    if (length < 4) {
        return std::unexpected(DecodeError{ErrType::BadMatch,
                                           static_cast<std::uint16_t>(BadMatchCode::BadLen),
                                           "ofp_match.length " + std::to_string(length) + " < 4"});
    }
    if (m.type != 1 /* OFPMT_OXM */ && m.type != 0 /* OFPMT_STANDARD, 1.1 only */) {
        return std::unexpected(DecodeError{ErrType::BadMatch,
                                           static_cast<std::uint16_t>(BadMatchCode::BadType),
                                           "ofp_match.type " + std::to_string(m.type)});
    }

    Reader body = r.sub(static_cast<std::size_t>(length) - 4, "match body");
    if (!r.ok()) return std::unexpected(*r.error());
    while (!body.empty()) {
        auto tlv = decode_oxm_tlv(body);
        if (!tlv) return std::unexpected(tlv.error());
        const std::uint32_t key = tlv_key(*tlv);
        // A field may appear once (A.2.3.6). Silently keeping the last would make two different
        // messages decode the same, which is the class of bug a known-answer corpus exists to
        // catch, so it is a refusal.
        if (!m.fields.emplace(key, *tlv).second) {
            return std::unexpected(DecodeError{ErrType::BadMatch,
                                               static_cast<std::uint16_t>(BadMatchCode::DupField),
                                               std::string(tlv->name().empty() ? "oxm" : tlv->name())});
        }
        m.wire_order.push_back(key);
    }
    if (!body.ok()) return std::unexpected(*body.error());

    // The whole structure is padded to a multiple of 8 (A.2.3.1).
    const std::size_t consumed = r.offset() - start;
    const std::size_t padding = (8 - (consumed % 8)) % 8;
    r.pad(padding);
    if (!r.ok()) return std::unexpected(*r.error());
    return m;
}

}  // namespace netlab::openflow

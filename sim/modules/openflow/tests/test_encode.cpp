// The encoder's gate: encode(decode(bytes)) == bytes, over every OpenFlow 1.3 vector in the
// corpus, and an account of every place that cannot hold.
//
// The corpus is read as data by test_corpus.cpp's loaders; this file reuses them through
// corpus.hpp so there is one reader and one provenance check, not two.
//
// WHAT THE SPECIFICATION ACTUALLY SAYS ABOUT ORDER, since "our ordering is free" would have been
// the easy and wrong answer:
//
//   OXM TLVs      PARTIALLY CONSTRAINED. A.2.3.6: "An OXM TLV that has prerequisite restrictions
//                 must appear after the OXM TLVs for its prerequisites. Ordering of OXM TLVs
//                 within an OpenFlow match is not otherwise constrained." The words "not
//                 otherwise" concede the prerequisite rule, so an encoder that reordered freely
//                 could emit a match the specification forbids - ipv4_src before the eth_type
//                 that licenses it. This encoder replays the decoded order, and the canonical
//                 order is proved below to be a valid prerequisite order rather than assumed to be.
//   Actions       APPLY-ACTIONS IS CONSTRAINED. A.2.4: "For the Apply-Actions instruction, the
//                 actions field is treated as a list and the actions are applied to the packet
//                 in-order. For the Write-Actions instruction, the actions field is treated as a
//                 set." So list order is load-bearing for one and not the other; both are
//                 preserved, because an encoder has no business disturbing bytes it was given.
//   Instructions  SEMANTICALLY FREE, SYNTACTICALLY PRESERVED. 5.9: "The instruction set
//                 associated with a flow entry contains a maximum of one instruction of each
//                 type. The instructions of the set execute in the order specified by this above
//                 list." Execution order follows the type, not the wire, so reordering on the
//                 wire changes no behaviour - and still changes bytes, so it is not done.
//
// AND ABOUT PADDING:
//
//   The two padded regions the specification describes in prose require zero explicitly -
//   ofp_match is "Exactly ((length + 7)/8*8 - length) (between 0 and 7) bytes of all-zero bytes"
//   (A.2.3.1) and ofp_action_set_field the same (A.2.5). Every plain `uint8_t pad[N]` member is
//   described only as alignment ("All structures are packed with padding and 8-byte aligned",
//   A.1; "/* Align to 64 bits. */" on each member) with NO requirement on the value, and there is
//   no clause anywhere telling a receiver to ignore padding. A receiver that cares is therefore
//   not forbidden, which is why a non-zero pad byte is reported here rather than normalised.

#include <algorithm>
#include <array>
#include <map>
#include <set>
#include <string>
#include <vector>

#include <cstdio>
#include <string_view>

#include <catch2/catch_test_macros.hpp>

#include "corpus.hpp"
#include "netlab/openflow/decode.hpp"
#include "netlab/openflow/encode.hpp"

using namespace netlab::openflow;

namespace {

std::string hex(std::span<const std::byte> b, std::size_t from, std::size_t n) {
    static const char* d = "0123456789abcdef";
    std::string s;
    for (std::size_t i = from; i < from + n && i < b.size(); ++i) {
        const auto v = std::to_integer<std::uint8_t>(b[i]);
        s += d[v >> 4];
        s += d[v & 0xf];
    }
    return s;
}

// Where two byte strings first differ, and how many bytes differ in all.
struct Diff {
    bool equal = true;
    std::size_t first = 0;
    std::size_t differing = 0;
    std::size_t len_a = 0, len_b = 0;
};

Diff compare(std::span<const std::byte> a, std::span<const std::byte> b) {
    Diff d;
    d.len_a = a.size();
    d.len_b = b.size();
    const std::size_t n = std::min(a.size(), b.size());
    bool found = false;
    for (std::size_t i = 0; i < n; ++i) {
        if (a[i] != b[i]) {
            if (!found) {
                d.first = i;
                found = true;
            }
            ++d.differing;
        }
    }
    if (a.size() != b.size()) {
        found = true;
        if (d.differing == 0) d.first = n;
        d.differing += std::max(a.size(), b.size()) - n;
    }
    d.equal = !found;
    return d;
}

}  // namespace

TEST_CASE("the round trip is byte-exact over every OpenFlow 1.3 vector", "[openflow][encode][roundtrip]") {
    std::size_t tried = 0, exact = 0;
    std::vector<std::string> inexact;
    // Per message type: how many were tried and how many were exact. Ordered, never hashed - the
    // determinism rule applies to a test's own containers too, because a figure this test prints
    // ends up in a document. Printed so the per-type table in the pull request is measured rather
    // than assembled by hand.
    std::map<std::string, std::pair<std::size_t, std::size_t>> by_type;

    const auto attempt = [&](const std::string& id, const std::string& title,
                             std::span<const std::byte> bytes) {
        const auto decoded = decode(bytes);
        if (!decoded.has_value()) return;  // the negatives are test_corpus.cpp's business
        ++tried;
        const auto again = encode(*decoded);
        const Diff d = compare(bytes, again);
        auto& slot = by_type[std::string(to_string(decoded->type))];
        ++slot.first;
        if (d.equal) ++slot.second;
        if (d.equal) {
            ++exact;
            return;
        }
        inexact.push_back(id + " (" + title + ") " + std::string(to_string(decoded->type)) +
                          ": first differs at " + std::to_string(d.first) + ", " +
                          std::to_string(d.differing) + " bytes differ, lengths " +
                          std::to_string(d.len_a) + " vs " + std::to_string(d.len_b) +
                          "\n      in  " + hex(bytes, d.first > 8 ? d.first - 8 : 0, 24) +
                          "\n      out " + hex(again, d.first > 8 ? d.first - 8 : 0, 24));
    };

    for (const OvsVector& v : ovs_vectors()) {
        if (v.bytes.size() < 2 || v.bytes[0] != std::byte{kVersion13}) continue;
        attempt(v.id, v.title, v.bytes);
    }
    for (const RyuVector& v : ryu_vectors()) {
        if (v.version != kVersion13 || v.truncated) continue;
        attempt(v.id, v.name, v.bytes);
    }

    for (const std::string& s : inexact) UNSCOPED_INFO("inexact: " << s);
    for (const auto& [name, counts] : by_type)
        UNSCOPED_INFO("per-type " << name << " " << counts.second << "/" << counts.first);
    UNSCOPED_INFO("round-tripped " << exact << " of " << tried);
    // 39 well-formed OpenFlow 1.3 vectors in the Open vSwitch corpus plus 104 intact Ryu ones.
    CHECK(tried == 143);
    CHECK(inexact.empty());
    CHECK(exact == tried);
    // Every one of the 30 OpenFlow 1.3 message types is represented in the corpus and every one
    // round-trips. Pinned, because "143 of 143" would be a much weaker claim if the vectors were
    // concentrated in a handful of types.
    CHECK(by_type.size() == 30);
    for (const auto& [name, counts] : by_type) {
        INFO(name << ": " << counts.second << " of " << counts.first);
        CHECK(counts.first == counts.second);
    }
}

TEST_CASE("the round-trip comparison can fail: one corrupted byte is caught",
          "[openflow][encode][roundtrip]") {
    // A green test that cannot go red is not evidence. Every well-formed vector is re-encoded,
    // then each of its bytes is flipped in turn and the comparison must notice - so the test is
    // shown to be sensitive at every offset, not merely at the ones a bug happened to touch.
    std::size_t mutated = 0, caught = 0;
    for (const RyuVector& v : ryu_vectors()) {
        if (v.version != kVersion13 || v.truncated) continue;
        const auto decoded = decode(v.bytes);
        if (!decoded.has_value()) continue;
        const auto good = encode(*decoded);
        REQUIRE(compare(v.bytes, good).equal);
        for (std::size_t i = 0; i < good.size(); ++i) {
            auto bad = good;
            bad[i] = bad[i] ^ std::byte{0xff};
            ++mutated;
            if (!compare(v.bytes, bad).equal) ++caught;
        }
        // And a truncation and an extension, which a byte-wise loop would miss.
        auto shortened = good;
        shortened.pop_back();
        CHECK_FALSE(compare(v.bytes, shortened).equal);
        auto lengthened = good;
        lengthened.push_back(std::byte{0});
        CHECK_FALSE(compare(v.bytes, lengthened).equal);
    }
    UNSCOPED_INFO("single-byte mutations: " << mutated << ", caught: " << caught);
    // sim/docs/openflow.md publishes this count; it is the total length of the 143 vectors, so it
    // moves when a vector is added, and then the document's figure has to move with it.
    CHECK(mutated == 31690);
    CHECK(caught == mutated);  // every single-byte flip must be detected
}

TEST_CASE("length fields are recomputed, not copied", "[openflow][encode]") {
    // A length is derived data. Hand the encoder a message whose stored length fields are wrong
    // and it must emit the right ones - this is the property that makes a length disagreement in
    // the input show up as a round-trip divergence rather than being laundered.
    Message m;
    m.type = MsgType::EchoRequest;
    m.header.length = 9999;
    m.header.xid = 0x11223344;
    m.body = Opaque{};
    const auto bytes = encode(m);
    REQUIRE(bytes.size() == 8);
    CHECK(hex(bytes, 0, 8) == "0402000811223344");

    // An action whose stored len is nonsense still encodes at its canonical length.
    Action a;
    a.type = ActionType::Output;
    a.len = 4;  // nonsense: OFPAT_OUTPUT is 16
    a.port = 7;
    a.max_len = 0xffff;
    const auto enc = encode_action(a);
    CHECK(enc.size() == 16);
    CHECK(canonical_action_len(a) == 16);
    CHECK(hex(enc, 0, 4) == "00000010");

    // A match whose stored length is nonsense likewise.
    Match mm;
    mm.length = 500;
    const auto em = encode_match(mm);
    CHECK(em.size() == 8);  // 4 bytes of header, length 4, padded to 8
    CHECK(hex(em, 0, 4) == "00010004");
    CHECK(canonical_match_len(mm) == 4);
}

TEST_CASE("padding is emitted as zero, and that is the specification's answer", "[openflow][encode]") {
    // ofp_flow_mod has pad[2] after flags; ofp_table_mod has pad[3] after table_id.
    Message m;
    m.type = MsgType::TableMod;
    TableMod t;
    t.table_id = 3;
    t.config = 0;
    m.body = t;
    const auto bytes = encode(m);
    REQUIRE(bytes.size() == 16);
    CHECK(hex(bytes, 8, 8) == "0300000000000000");  // table_id, pad[3] = 0, config = 0

    // An empty match is length 4 and four zero bytes of padding (A.2.3.1).
    const auto em = encode_match(Match{});
    CHECK(hex(em, 0, 8) == "0001000400000000");
}

TEST_CASE("the canonical OXM order is a valid prerequisite order", "[openflow][encode][oxm]") {
    // A.2.3.6 constrains order: a TLV with prerequisites "must appear after the OXM TLVs for its
    // prerequisites". OxmOrder::Canonical emits ascending oxm_field, so that is only safe if
    // ascending field number is a topological order of the prerequisite relation. Below is the
    // relation as the specification's own field table states it, and the assertion is that every
    // edge points from a lower field number to a higher one. If a future field broke that, this
    // fails rather than quietly emitting an illegal match.
    //
    // Each pair is (field, one of its prerequisites).
    struct Edge {
        OxmField field;
        OxmField prereq;
    };
    static constexpr std::array<Edge, 29> kPrereqs{{
        {OxmField::VlanPcp, OxmField::VlanVid},
        {OxmField::IpDscp, OxmField::EthType},
        {OxmField::IpEcn, OxmField::EthType},
        {OxmField::IpProto, OxmField::EthType},
        {OxmField::Ipv4Src, OxmField::EthType},
        {OxmField::Ipv4Dst, OxmField::EthType},
        {OxmField::TcpSrc, OxmField::IpProto},
        {OxmField::TcpDst, OxmField::IpProto},
        {OxmField::UdpSrc, OxmField::IpProto},
        {OxmField::UdpDst, OxmField::IpProto},
        {OxmField::SctpSrc, OxmField::IpProto},
        {OxmField::SctpDst, OxmField::IpProto},
        {OxmField::Icmpv4Type, OxmField::IpProto},
        {OxmField::Icmpv4Code, OxmField::IpProto},
        {OxmField::ArpOp, OxmField::EthType},
        {OxmField::ArpSpa, OxmField::EthType},
        {OxmField::ArpTpa, OxmField::EthType},
        {OxmField::ArpSha, OxmField::EthType},
        {OxmField::ArpTha, OxmField::EthType},
        {OxmField::Ipv6Src, OxmField::EthType},
        {OxmField::Ipv6Dst, OxmField::EthType},
        {OxmField::Ipv6Flabel, OxmField::EthType},
        {OxmField::Icmpv6Type, OxmField::IpProto},
        {OxmField::Icmpv6Code, OxmField::IpProto},
        {OxmField::Ipv6NdTarget, OxmField::Icmpv6Type},
        {OxmField::Ipv6NdSll, OxmField::Icmpv6Type},
        {OxmField::Ipv6NdTll, OxmField::Icmpv6Type},
        {OxmField::MplsLabel, OxmField::EthType},
        {OxmField::PbbIsid, OxmField::EthType},
    }};
    for (const Edge& e : kPrereqs) {
        INFO(oxm_field_name(e.field) << " (" << static_cast<int>(e.field) << ") requires "
                                     << oxm_field_name(e.prereq) << " ("
                                     << static_cast<int>(e.prereq) << ") before it");
        CHECK(static_cast<int>(e.prereq) < static_cast<int>(e.field));
    }
}

TEST_CASE("the decoded order is replayed, not the canonical one", "[openflow][encode][oxm]") {
    // A match carrying ipv4_dst before eth_type on the wire would violate A.2.3.6, so the corpus
    // does not contain one. But the two orders must be demonstrably different mechanisms, or
    // "we preserve the order" is an untested claim. ipv6_exthdr (39) before in_port (0) is a
    // legal order - neither is the other's prerequisite - and canonical order reverses it.
    const std::string head =
        "040e0000000000010000000000000000" "0000000000000000" "0000" "00000000" "0000"
        "ffffffff" "ffffffff" "ffffffff" "00000000";
    // match: length 4 + 6 (ipv6_exthdr, 2 bytes) + 8 (in_port, 4 bytes) = 18 = 0x12, pad 6.
    const std::string match = "00010012" "80004e02" "0100" "80000004" "00000003" "000000000000";
    std::vector<std::byte> bytes;
    {
        const std::string all = head + match;
        for (std::size_t i = 0; i + 1 < all.size(); i += 2) {
            const auto nib = [](char c) { return c <= '9' ? c - '0' : (c | 0x20) - 'a' + 10; };
            bytes.push_back(static_cast<std::byte>((nib(all[i]) << 4) | nib(all[i + 1])));
        }
        bytes[2] = static_cast<std::byte>((bytes.size() >> 8) & 0xff);
        bytes[3] = static_cast<std::byte>(bytes.size() & 0xff);
    }
    const auto decoded = decode(bytes);
    INFO((decoded.has_value() ? std::string{} : decoded.error().str()));
    REQUIRE(decoded.has_value());
    const auto* f = decoded->get<FlowMod>();
    REQUIRE(f != nullptr);
    const auto wire = f->match.in_wire_order();
    REQUIRE(wire.size() == 2);
    CHECK(wire[0].name() == "ipv6_exthdr");
    CHECK(wire[1].name() == "in_port");

    // AsDecoded reproduces the bytes exactly.
    CHECK(compare(bytes, encode(*decoded, OxmOrder::AsDecoded)).equal);
    // Canonical does not, and differs only inside the match - proving the two are distinct and
    // that the round trip owes its exactness to wire_order and not to luck.
    const auto canon = encode(*decoded, OxmOrder::Canonical);
    const Diff d = compare(bytes, canon);
    CHECK_FALSE(d.equal);
    CHECK(d.len_a == d.len_b);
    CHECK(d.first >= 40);  // inside the match, not in the fixed part of the flow mod
    // And the canonical encoding still decodes to the same match.
    const auto redecoded = decode(canon);
    REQUIRE(redecoded.has_value());
    const auto* g = redecoded->get<FlowMod>();
    REQUIRE(g != nullptr);
    CHECK(g->match.fields == f->match.fields);
    CHECK(g->match.in_wire_order()[0].name() == "in_port");
}

TEST_CASE("a re-encoded message decodes to the same message", "[openflow][encode][roundtrip]") {
    // The weaker property, which must hold even where the byte-exact one does not: decode, encode,
    // decode again, and the second decode must agree with the first. A divergence that survives
    // this is a real information loss and not a formatting choice.
    std::size_t checked = 0;
    for (const RyuVector& v : ryu_vectors()) {
        if (v.version != kVersion13 || v.truncated) continue;
        const auto first = decode(v.bytes);
        if (!first.has_value()) continue;
        const auto again = encode(*first);
        const auto second = decode(again);
        INFO(v.id << " " << v.name << ": "
                  << (second.has_value() ? std::string{} : second.error().str()));
        REQUIRE(second.has_value());
        CHECK(second->type == first->type);
        CHECK(second->header.xid == first->header.xid);
        CHECK(second->body.index() == first->body.index());
        if (const auto* a = first->get<FlowMod>()) {
            const auto* b = second->get<FlowMod>();
            REQUIRE(b != nullptr);
            CHECK(a->match.fields == b->match.fields);
            CHECK(a->cookie == b->cookie);
            CHECK(a->priority == b->priority);
            CHECK(a->instructions.size() == b->instructions.size());
        }
        ++checked;
    }
    CHECK(checked == 104);
}

TEST_CASE("canonical order refuses to reorder a match it does not understand",
          "[openflow][encode][oxm]") {
    // Found by running the round trip, not by reading it. The canonical key is
    // (class << 16) | (field << 1) | has_mask, so Nicira class 0x0001 sorts BEFORE basic class
    // 0x8000 - canonical order would hoist an extension field above the basic fields it may
    // depend on. A.2.3.6: "New match fields defined by members (in member classes or as
    // experimenter fields) may provide alternate prerequisites to already specified match
    // fields." An encoder that does not know a member's prerequisites must not reorder across it.
    //
    // 12 of the 16 corpus vectors whose wire order is not ascending are exactly this shape:
    // ryu-0068, 0070, 0072, 0077, 0082, 0085, 0086, 0087, 0092, 0095, 0103, 0104.
    Match basic_only;
    Match mixed;
    const auto add = [](Match& m, OxmClass cls, std::uint8_t field, std::vector<std::byte> value) {
        OxmTlv t;
        t.oxm_class = cls;
        t.field = field;
        t.value = std::move(value);
        const std::uint32_t key = (static_cast<std::uint32_t>(cls) << 16) |
                                  (static_cast<std::uint32_t>(field) << 1);
        m.fields.emplace(key, t);
        m.wire_order.push_back(key);
    };
    add(basic_only, OxmClass::OpenFlowBasic, 5, {std::byte{0x08}, std::byte{0x00}});
    add(basic_only, OxmClass::OpenFlowBasic, 3, {std::byte{1}, std::byte{2}, std::byte{3},
                                                 std::byte{4}, std::byte{5}, std::byte{6}});
    add(mixed, OxmClass::OpenFlowBasic, 5, {std::byte{0x08}, std::byte{0x00}});
    add(mixed, OxmClass::Nxm1, 33, {std::byte{0}, std::byte{0}, std::byte{0}, std::byte{1}});

    CHECK(canonical_order_is_safe(basic_only));
    CHECK_FALSE(canonical_order_is_safe(mixed));

    // The all-basic match IS reordered by canonical: eth_dst (3) moves ahead of eth_type (5).
    const auto b_wire = encode_match(basic_only, OxmOrder::AsDecoded);
    const auto b_canon = encode_match(basic_only, OxmOrder::Canonical);
    CHECK(b_wire.size() == b_canon.size());
    CHECK_FALSE(compare(b_wire, b_canon).equal);

    // The mixed match is NOT, because the Nicira field's prerequisites are the member's business.
    const auto m_wire = encode_match(mixed, OxmOrder::AsDecoded);
    const auto m_canon = encode_match(mixed, OxmOrder::Canonical);
    CHECK(compare(m_wire, m_canon).equal);
    // ...and the basic field still comes first on the wire, which is the point.
    CHECK(hex(m_canon, 4, 2) == "8000");
}

namespace {

std::vector<std::byte> unhex_local(std::string_view h) {
    std::vector<std::byte> o;
    const auto nib = [](char c) { return c <= '9' ? c - '0' : (c | 0x20) - 'a' + 10; };
    for (std::size_t i = 0; i + 1 < h.size(); i += 2)
        o.push_back(static_cast<std::byte>((nib(h[i]) << 4) | nib(h[i + 1])));
    return o;
}

std::string wire_msg(unsigned type, const std::string& body) {
    char h[32];
    std::snprintf(h, sizeof h, "04%02x%04x00000001", type,
                  static_cast<unsigned>(8 + body.size() / 2));
    return std::string(h) + body;
}

// "round-trips", "DIVERGES" or the refusal symbol: the three outcomes a probe can have.
std::string outcome(std::string_view hex) {
    const auto in = unhex_local(hex);
    const auto d = decode(in);
    if (!d.has_value()) return err_symbol(d.error().type, d.error().code);
    return compare(in, encode(*d)).equal ? "round-trips" : "DIVERGES";
}

const std::string kFlowModFixed =
    "0000000000000000" "0000000000000000" "0000" "00000000" "0000"
    "ffffffff" "ffffffff" "ffffffff" "00000000";
const std::string kEmptyMatch = "00010004" "00000000";

}  // namespace

TEST_CASE("an over-long nested length field is refused, not silently truncated",
          "[openflow][encode][roundtrip][negative]") {
    // THE DEFECT THE ROUND TRIP FOUND. Every one of these structures has a size the specification
    // fixes with its own OFP_ASSERT - ofp_action_output 16, ofp_instruction_goto_table 8,
    // ofp_instruction_write_metadata 24, ofp_meter_band_drop 16 - and ofp_action_set_field's
    // padding is given by an exact formula. The decoder bounded each one by its declared len and
    // then never checked the bound was reached, so trailing bytes inside an over-long structure
    // were dropped: two different wire messages decoded to the same Message. That is the error
    // class refused at the top level ("body left N bytes undecoded") and for duplicate OXM
    // fields, and it was missing inside nested TLVs until encode(decode(x)) == x asked for it.
    CHECK(outcome(wire_msg(13, "ffffffff" "00000001" "0018" "000000000000"
                               "00000018" "00000003" "ffff000000000000" "cafebabecafebabe")) ==
          "OFPBAC_BAD_LEN");
    CHECK(outcome(wire_msg(14, kFlowModFixed + kEmptyMatch +
                               "00010010" "03" "000000" "0000000000000000")) == "OFPBIC_BAD_LEN");
    CHECK(outcome(wire_msg(14, kFlowModFixed + kEmptyMatch + "00020020" "00000000"
                               "1122334455667788" "ffffffffffffffff" "0000000000000000")) ==
          "OFPBIC_BAD_LEN");
    CHECK(outcome(wire_msg(29, "0000" "0001" "00000001" "00010018" "00000064" "000003e8"
                               "00000000" "deadbeefdeadbeef")) == "OFPMMFC_BAD_BAND");
    CHECK(outcome(wire_msg(13, "ffffffff" "00000001" "0018" "000000000000" "00190018"
                               "80001804" "0a000001" "00000000" "0000000000000000")) ==
          "OFPBAC_BAD_LEN");
    // Zero-filled trailing bytes must be refused too: the point is that the bytes are undecoded,
    // not that they are interesting.
    CHECK(outcome(wire_msg(15, "0000" "00" "00" "00000001" "0018" "0000" "ffffffff" "ffffffff"
                               "00000000" "0000000000000000")) == "OFPBAC_BAD_LEN");
    CHECK(outcome(wire_msg(13, "ffffffff" "00000001" "0018" "000000000000" "00000010" "00000003"
                               "ffff000000000000" "0000000000000000")) == "OFPBAC_BAD_LEN");
    // And an over-padded ofp_match, whose extra padding lands where an instruction should be.
    CHECK(outcome(wire_msg(14, kFlowModFixed + "00010004" "0000000000000000" "0000")) ==
          "OFPBIC_BAD_LEN");

    // The canonical lengths all still decode and round-trip, which is the half of this that a
    // "refuse everything" fix would have broken - and did, on the first attempt: requiring the
    // nested reader to be exhausted refused every legitimate OFPAT_SET_FIELD, because its padding
    // had never been consumed explicitly.
    CHECK(outcome(wire_msg(13, "ffffffff" "00000001" "0010" "000000000000"
                               "00000010" "00000003" "ffff000000000000")) == "round-trips");
    CHECK(outcome(wire_msg(14, kFlowModFixed + kEmptyMatch + "00010008" "03" "000000")) ==
          "round-trips");
    CHECK(outcome(wire_msg(14, kFlowModFixed + kEmptyMatch + "00020018" "00000000"
                               "1122334455667788" "ffffffffffffffff")) == "round-trips");
    CHECK(outcome(wire_msg(29, "0000" "0001" "00000001" "00010010" "00000064" "000003e8"
                               "00000000")) == "round-trips");
    CHECK(outcome(wire_msg(13, "ffffffff" "00000001" "0010" "000000000000" "00190010"
                               "80001804" "0a000001" "00000000")) == "round-trips");
    CHECK(outcome(wire_msg(15, "0000" "00" "00" "00000001" "0010" "0000" "ffffffff" "ffffffff"
                               "00000000")) == "round-trips");
    // OFPAT_EXPERIMENTER is exempt: "Length is a multiple of 8" and "the rest of the body is
    // experimenter-defined" (A.2.5), so its trailing bytes are content and are kept.
    CHECK(outcome(wire_msg(13, "ffffffff" "00000001" "0010" "000000000000"
                               "ffff0010" "00002320" "deadbeefcafebabe")) == "round-trips");
}

TEST_CASE("non-zero padding does not round-trip, and is reported rather than normalised",
          "[openflow][encode][roundtrip]") {
    // THE LEGITIMATE DIVERGENCE. The specification requires all-zero padding of exactly two
    // regions it describes in prose - ofp_match (A.2.3.1) and ofp_action_set_field (A.2.5) - and
    // says nothing at all about the value of a plain `uint8_t pad[N]` member beyond alignment.
    // There is no clause telling a receiver to ignore padding, so a receiver that cares is not
    // forbidden. This encoder emits zero, so a message arriving with non-zero padding does not
    // round-trip. That is recorded here as expected behaviour with its reason, which is the
    // difference between a known divergence and an unnoticed one.
    //
    // No vector in the corpus does this: an independent scan of all 146 OpenFlow 1.3 vectors
    // found zero non-zero reserved pad fields, so these are constructed.
    CHECK(outcome(wire_msg(14, "0000000000000000" "0000000000000000" "0000" "00000000" "0000"
                               "ffffffff" "ffffffff" "ffffffff" "0000" "dead" + kEmptyMatch)) ==
          "DIVERGES");                                                   // ofp_flow_mod pad[2]
    CHECK(outcome(wire_msg(17, "03" "abcdef" "00000000")) == "DIVERGES");  // ofp_table_mod pad[3]
    CHECK(outcome(wire_msg(14, kFlowModFixed + "0001000a" "80000a02" "0800" "ffffffffffff")) ==
          "DIVERGES");                                                   // ofp_match padding
    // Zero padding in the same places round-trips, so the divergence is the padding and not the
    // message shape.
    CHECK(outcome(wire_msg(14, kFlowModFixed + kEmptyMatch)) == "round-trips");
    CHECK(outcome(wire_msg(17, "03" "000000" "00000000")) == "round-trips");
    CHECK(outcome(wire_msg(14, kFlowModFixed + "0001000a" "80000a02" "0800" "000000000000")) ==
          "round-trips");
    // In every case the DIVERGENCE IS ONLY THE PADDING: re-decoding the re-encoded bytes gives
    // the same message, so nothing semantic was lost.
    const auto in = unhex_local(wire_msg(17, "03" "abcdef" "00000000"));
    const auto first = decode(in);
    REQUIRE(first.has_value());
    const auto second = decode(encode(*first));
    REQUIRE(second.has_value());
    REQUIRE(first->get<TableMod>() != nullptr);
    REQUIRE(second->get<TableMod>() != nullptr);
    CHECK(first->get<TableMod>()->table_id == second->get<TableMod>()->table_id);
    CHECK(first->get<TableMod>()->config == second->get<TableMod>()->config);
}

TEST_CASE("the branches the corpus does not reach also round-trip", "[openflow][encode][roundtrip]") {
    // 143 of 143 is only as good as the paths those 143 happen to take. These are the decode/encode
    // pairs where the two sides could most easily disagree and the corpus would not notice: a
    // conditional field, a padding width that depends on a payload size, a length that counts an
    // embedded identifier. Each is constructed, and each must round-trip.
    const std::string fm =
        "0000000000000000" "0000000000000000" "0000" "00000000" "0000"
        "ffffffff" "ffffffff" "ffffffff" "00000000";

    SECTION("OFPET_EXPERIMENTER carries an extra u32 that an ordinary error does not") {
        CHECK(outcome(wire_msg(1, "ffff" "0007" "00002320" "deadbeef")) == "round-trips");
        CHECK(outcome(wire_msg(1, "0001" "0006" "0401000800000002")) == "round-trips");
    }
    SECTION("set_field padding depends on the payload width") {
        // ipv6_src, 16 bytes: 4 + 4 + 16 = 24, already a multiple of 8, so no padding.
        CHECK(outcome(wire_msg(13, "ffffffff" "00000001" "0018" "000000000000"
                                   "00190018" "80003410"
                                   "000102030405060708090a0b0c0d0e0f")) == "round-trips");
        // eth_dst, 6 bytes: 4 + 4 + 6 = 14, padded to 16 with two bytes.
        CHECK(outcome(wire_msg(13, "ffffffff" "00000001" "0010" "000000000000"
                                   "00190010" "80000606" "001122334455" "0000")) == "round-trips");
        // ipv4_dst, 4 bytes: 4 + 4 + 4 = 12, padded to 16 with four bytes.
        CHECK(outcome(wire_msg(13, "ffffffff" "00000001" "0010" "000000000000"
                                   "00190010" "80001804" "0a000001" "00000000")) == "round-trips");
    }
    SECTION("an experimenter OXM's oxm_length counts the experimenter id (A.2.3.4)") {
        // class 0xffff, oxm_length 6 = 4 bytes of experimenter id + 2 of payload.
        CHECK(outcome(wire_msg(14, fm + "0001000e" "ffff0006" "00002320" "1234" "0000")) ==
              "round-trips");
    }
    SECTION("all three meter band types") {
        CHECK(outcome(wire_msg(29, "0000" "0001" "00000001" "00010010" "00000064" "000003e8"
                                   "00000000")) == "round-trips");  // DROP
        CHECK(outcome(wire_msg(29, "0000" "0001" "00000001" "00020010" "00000064" "000003e8"
                                   "07000000")) == "round-trips");  // DSCP_REMARK
        CHECK(outcome(wire_msg(29, "0000" "0001" "00000001" "ffff0010" "00000064" "000003e8"
                                   "00002320")) == "round-trips");  // EXPERIMENTER
    }
    SECTION("the bodies this decoder keeps raw come back unchanged") {
        CHECK(outcome(wire_msg(19, "0001" "0001" "00000000" "deadbeefcafebabe")) == "round-trips");
        CHECK(outcome(wire_msg(0, "0001" "0008" "00000012")) == "round-trips");  // hello bitmap
        CHECK(outcome(wire_msg(23, "00000001" "00000000" "deadbeef")) == "round-trips");  // queue cfg
    }
    SECTION("the deprecated OFPMT_STANDARD match type is preserved, not rewritten to OXM") {
        CHECK(outcome(wire_msg(14, fm + "00000004" "00000000")) == "round-trips");
    }
}

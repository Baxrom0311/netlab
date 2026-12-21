// Decoder unit cases: the pieces the corpus exercises only indirectly, and the refusals a
// well-formed-looking message must still earn.
#include <cstdio>
#include <string>
#include <vector>

#include <catch2/catch_test_macros.hpp>

#include "netlab/openflow/decode.hpp"

using namespace netlab::openflow;

namespace {

std::vector<std::byte> unhex(std::string_view h) {
    std::vector<std::byte> out;
    const auto nib = [](char c) {
        return c <= '9' ? c - '0' : (c | 0x20) - 'a' + 10;
    };
    for (std::size_t i = 0; i + 1 < h.size(); i += 2)
        out.push_back(static_cast<std::byte>((nib(h[i]) << 4) | nib(h[i + 1])));
    return out;
}

// Build a message from its body, computing header.length. Writing the length by hand is an
// arithmetic error waiting to happen - it cost one round of this very test, where every hand-
// counted vector came back as "truncated to 63 bytes from 64" and hid the refusals being checked.
std::string msg(unsigned type, std::string_view body_hex) {
    const std::size_t len = 8 + body_hex.size() / 2;
    char hdr[64];
    std::snprintf(hdr, sizeof hdr, "04%02x%04x00000001", type, static_cast<unsigned>(len & 0xffffu));
    return std::string(hdr) + std::string(body_hex);
}

std::string refusal(std::string_view hex) {
    const auto bytes = unhex(hex);
    const auto r = decode(bytes);
    if (r.has_value()) return "<accepted>";
    return err_symbol(r.error().type, r.error().code);
}

// An OFPT_FLOW_MOD body up to the match, OFPFC_ADD on table 0 with no timeouts: 40 bytes.
constexpr const char* kFlowModFixed =
    "0000000000000000"  // cookie
    "0000000000000000"  // cookie_mask
    "00"                // table_id
    "00"                // command = OFPFC_ADD
    "0000"              // idle_timeout
    "0000"              // hard_timeout
    "0000"              // priority
    "ffffffff"          // buffer_id = OFP_NO_BUFFER
    "ffffffff"          // out_port = OFPP_ANY
    "ffffffff"          // out_group = OFPG_ANY
    "0000"              // flags
    "0000";             // pad

std::string flow_mod(std::string_view match_and_instructions) {
    return msg(14, std::string(kFlowModFixed) + std::string(match_and_instructions));
}

std::string packet_out(std::string_view actions_hex, std::string_view data_hex = "",
                       const char* buffer_id = "ffffffff") {
    char alen[16];
    std::snprintf(alen, sizeof alen, "%04x", static_cast<unsigned>(actions_hex.size() / 2));
    return msg(13, std::string(buffer_id) + "00000001" + alen + "000000000000" +
                       std::string(actions_hex) + std::string(data_hex));
}

}  // namespace

TEST_CASE("the OXM field table is the specification's", "[openflow][oxm]") {
    // 40 fields, oxm_field 0..39 (1.3.0, A.2.3.7 table 12). The enumerator's value IS the field
    // number, so an off-by-one here would mis-decode every match in the corpus.
    CHECK(oxm_field_name(OxmField::InPort) == "in_port");
    CHECK(oxm_field_name(OxmField::Ipv6Exthdr) == "ipv6_exthdr");
    CHECK(static_cast<int>(OxmField::Ipv6Exthdr) == 39);
    CHECK(oxm_field_name(static_cast<OxmField>(40)).empty());
    CHECK(oxm_field_width(OxmField::EthDst) == 6);
    CHECK(oxm_field_width(OxmField::Ipv6Src) == 16);
    CHECK(oxm_field_width(OxmField::PbbIsid) == 3);  // three bytes, not four
    CHECK(oxm_field_is_maskable(OxmField::VlanVid));
    CHECK_FALSE(oxm_field_is_maskable(OxmField::EthType));
    CHECK_FALSE(oxm_field_is_maskable(OxmField::Ipv6NdTarget));
}

TEST_CASE("an OXM TLV whose length disagrees with its field is refused", "[openflow][oxm][negative]") {
    // An OXM header is FOUR bytes: oxm_class (2), oxm_field<<1 | has_mask (1), oxm_length (1).
    // So eth_type unmasked is 8000 0a 02 - class 0x8000, field 5 shifted left one, two bytes of
    // payload. Writing it as three bytes cost a round of this test, where every case came back
    // OFPBRC_BAD_LEN and hid the refusal being checked.
    //
    // ofp_match.length counts its own 4-byte header and the TLVs but not the padding, and the
    // whole structure is padded to a multiple of 8. An empty match is therefore length 4 followed
    // by 4 bytes of padding.
    SECTION("the right length decodes") {
        const auto bytes = unhex(flow_mod("0001000a" "80000a02" "0800" "000000000000"));
        const auto r = decode(bytes);
        INFO((r.has_value() ? std::string{} : r.error().str()));
        REQUIRE(r.has_value());
        const auto* f = r->get<FlowMod>();
        REQUIRE(f != nullptr);
        CHECK(f->command == FlowModCommand::Add);
        CHECK(f->match.length == 10);
        const OxmTlv* t = f->match.find(OxmField::EthType);
        REQUIRE(t != nullptr);
        CHECK(t->as_u64() == 0x0800);
        CHECK(f->instructions.empty());
    }
    SECTION("a length of 4 on a 2-byte field is refused") {
        CHECK(refusal(flow_mod("0001000c" "80000a04" "08000000" "00000000")) == "OFPBMC_BAD_LEN");
    }
    SECTION("the has-mask bit on a field that may not be masked is refused") {
        CHECK(refusal(flow_mod("0001000c" "80000b04" "08000000" "00000000")) == "OFPBMC_BAD_MASK");
    }
    SECTION("an oxm_field number the specification does not define is refused") {
        // field 63 in the basic class: there is no such field in OpenFlow 1.3.
        CHECK(refusal(flow_mod("0001000a" "80007e02" "0800" "000000000000")) == "OFPBMC_BAD_FIELD");
    }
    SECTION("the same field twice is refused, not silently collapsed") {
        CHECK(refusal(flow_mod("00010010" "80000a02" "0800" "80000a02" "0800")) == "OFPBMC_DUP_FIELD");
    }
    SECTION("ofp_match.length below its own 4-byte header is refused") {
        CHECK(refusal(flow_mod("00010002" "0000")) == "OFPBMC_BAD_LEN");
    }
    SECTION("ofp_match.type that is not OFPMT_OXM is refused") {
        CHECK(refusal(flow_mod("0002000a" "80000a02" "0800" "000000000000")) == "OFPBMC_BAD_TYPE");
    }
    SECTION("an oxm_length that overruns the match is refused") {
        // The match says 10 bytes; the TLV inside it claims a 200-byte payload. This is the case
        // a decoder that trusts oxm_length walks straight out of the match and into the
        // instructions, which is why the length is checked against the field's fixed width.
        CHECK(refusal(flow_mod("0001000a" "80000ac8" "0800" "000000000000")) == "OFPBMC_BAD_LEN");
    }
}

TEST_CASE("a masked OXM keeps value and mask apart", "[openflow][oxm]") {
    // eth_type=0x0800 (6 bytes) then ipv4_dst 10.0.0.0/8 (field 12, has_mask -> 0x19, length 8;
    // 12 bytes). ofp_match.length = 4 + 6 + 12 = 22 = 0x16, padded to 24 with two bytes.
    const auto bytes = unhex(flow_mod("00010016" "80000a02" "0800"
                                      "80001908" "0a000000" "ff000000" "0000"));
    const auto r = decode(bytes);
    INFO((r.has_value() ? std::string{} : r.error().str()));
    REQUIRE(r.has_value());
    const auto* f = r->get<FlowMod>();
    REQUIRE(f != nullptr);
    CHECK(f->match.length == 22);
    const OxmTlv* t = f->match.find(OxmField::Ipv4Dst);
    REQUIRE(t != nullptr);
    CHECK(t->has_mask);
    CHECK(t->as_u64() == 0x0a000000);
    CHECK(t->mask_as_u64() == 0xff000000);
    CHECK(t->name() == "ipv4_dst");
    // Wire order is kept: eth_type came first.
    const auto wire = f->match.in_wire_order();
    REQUIRE(wire.size() == 2);
    CHECK(wire[0].name() == "eth_type");
    CHECK(wire[1].name() == "ipv4_dst");
    // A masked and an unmasked entry for the same field are not the same TLV, so both can be
    // present and the ordered key keeps them apart.
    CHECK(f->match.fields.size() == 2);
}

TEST_CASE("action lengths are checked against the structure, not trusted", "[openflow][negative]") {
    SECTION("an action length that is not a multiple of 8 is refused") {
        CHECK(refusal(packet_out("0000000c" "00000001" "0000")) == "OFPBAC_BAD_LEN");
    }
    SECTION("an action length below its own header is refused") {
        CHECK(refusal(packet_out("00000004" "00000001")) == "OFPBAC_BAD_LEN");
    }
    SECTION("an unknown action type is refused") {
        CHECK(refusal(packet_out("00320008" "00000000")) == "OFPBAC_BAD_TYPE");
    }
    SECTION("set_field carrying a mask is refused") {
        // OFPAT_SET_FIELD (25) with ipv4_dst masked inside it: 4 + 12 = 16 bytes, well formed
        // byte for byte, and still not a legal action.
        CHECK(refusal(packet_out("00190010" "80001908" "0a000000" "ff000000")) ==
              "OFPBAC_BAD_SET_TYPE");
    }
    SECTION("set_field without a mask decodes") {
        const auto bytes = unhex(packet_out("00190010" "80001804" "0a000001" "00000000"));
        const auto r = decode(bytes);
        INFO((r.has_value() ? std::string{} : r.error().str()));
        REQUIRE(r.has_value());
        const auto* p = r->get<PacketOut>();
        REQUIRE(p != nullptr);
        REQUIRE(p->actions.size() == 1);
        REQUIRE(p->actions[0].field.has_value());
        CHECK(p->actions[0].field->name() == "ipv4_dst");
        CHECK(p->actions[0].field->as_u64() == 0x0a000001);
    }
    SECTION("a well-formed output action decodes") {
        const auto bytes = unhex(packet_out("00000010" "00000003" "ffff000000000000"));
        const auto r = decode(bytes);
        INFO((r.has_value() ? std::string{} : r.error().str()));
        REQUIRE(r.has_value());
        const auto* p = r->get<PacketOut>();
        REQUIRE(p != nullptr);
        REQUIRE(p->actions.size() == 1);
        CHECK(p->actions[0].type == ActionType::Output);
        CHECK(p->actions[0].port == 3);
        CHECK(p->actions[0].max_len == 0xffff);
        CHECK(p->data.empty());
    }
    SECTION("an actions_len that cuts an action in half is refused") {
        // actions_len says 12 and the region holds one 8-byte action and four stray bytes. The
        // action list is decoded inside a sub-reader bounded by actions_len, so the stray bytes
        // are a short action rather than the start of the packet data.
        const std::string body = std::string("ffffffff") + "00000001" + "000c" + "000000000000" +
                                 "000b0008" + "00000000" + "00000000";
        CHECK(refusal(msg(13, body)) == "OFPBAC_BAD_LEN");
    }
}

TEST_CASE("OFPT_PACKET_OUT may not name a buffer and carry a packet too", "[openflow][negative]") {
    // buffer_id 7 and four bytes of frame: the specification says the packet is either buffered
    // at the switch or carried, never both (A.3.7).
    CHECK(refusal(packet_out("00000010" "00000003" "ffff000000000000", "deadbeef", "00000007")) ==
          "OFPBRC_BAD_LEN");
    // Either alone is fine.
    CHECK(refusal(packet_out("00000010" "00000003" "ffff000000000000", "", "00000007")) == "<accepted>");
    CHECK(refusal(packet_out("00000010" "00000003" "ffff000000000000", "deadbeef")) == "<accepted>");
}

TEST_CASE("OFPTT_ALL is accepted only on a delete", "[openflow][negative]") {
    const auto with = [](const char* table_and_command) {
        return msg(14, std::string("0000000000000000" "0000000000000000") + table_and_command +
                           "00000000" "0000" "ffffffff" "ffffffff" "ffffffff" "00000000"
                           "00010004" "00000000");
    };
    CHECK(refusal(with("ff00")) == "OFPBRC_BAD_TABLE_ID");  // OFPTT_ALL with OFPFC_ADD
    CHECK(refusal(with("ff01")) == "OFPBRC_BAD_TABLE_ID");  // with OFPFC_MODIFY
    CHECK(refusal(with("ff03")) == "<accepted>");           // with OFPFC_DELETE
    CHECK(refusal(with("ff04")) == "<accepted>");           // with OFPFC_DELETE_STRICT
    // A.4.4's OFPFMFC_BAD_COMMAND, "Unsupported or unknown command". This read
    // "OFPET_FLOW_MOD_FAILED/1" until 2026-12-21, because `err_symbol` had no name table for this
    // error type and printed the raw number - and the number was wrong. Naming the codes is what
    // found it: a reader can tell OFPFMFC_BAD_COMMAND from OFPFMFC_TABLE_FULL and cannot tell 6
    // from 1.
    CHECK(refusal(with("0005")) == "OFPFMFC_BAD_COMMAND");  // command 5 does not exist
}

TEST_CASE("instructions are length-checked, and OFPIT_CLEAR_ACTIONS carries no actions",
          "[openflow][negative]") {
    // An instruction of length 16 whose type is CLEAR_ACTIONS and which then carries an 8-byte
    // OFPAT_COPY_TTL_OUT: well formed byte for byte, and still not a legal message.
    // An empty match is ofp_match.length 4 followed by four bytes of padding.
    constexpr const char* kEmptyMatch = "00010004" "00000000";
    CHECK(refusal(flow_mod(std::string(kEmptyMatch) + "00050010" "00000000" "000b0008" "00000000")) ==
          "OFPBIC_BAD_LEN");
    CHECK(refusal(flow_mod(std::string(kEmptyMatch) + "00050008" "00000000")) == "<accepted>");
    // An instruction length that is not a multiple of 8.
    CHECK(refusal(flow_mod(std::string(kEmptyMatch) + "0001000c" "00000000" "0000")) == "OFPBIC_BAD_LEN");
    // An instruction type the specification does not define.
    CHECK(refusal(flow_mod(std::string(kEmptyMatch) + "00090008" "00000000")) == "OFPBIC_UNKNOWN_INST");
    // A well-formed apply-actions with one output action.
    const auto bytes = unhex(flow_mod(std::string(kEmptyMatch) + "00040018" "00000000" "00000010"
                                      "00000003" "ffff000000000000"));
    const auto r = decode(bytes);
    INFO((r.has_value() ? std::string{} : r.error().str()));
    REQUIRE(r.has_value());
    const auto* f = r->get<FlowMod>();
    REQUIRE(f != nullptr);
    REQUIRE(f->instructions.size() == 1);
    CHECK(f->instructions[0].type == InstructionType::ApplyActions);
    REQUIRE(f->instructions[0].actions.size() == 1);
    CHECK(f->instructions[0].actions[0].port == 3);
}

TEST_CASE("the meter checks the corpus's three negative vectors exercise", "[openflow][negative]") {
    const auto meter = [](const char* command, const char* flags, const char* bands) {
        return msg(29, std::string(command) + flags + "00000001" + bands);
    };
    CHECK(refusal(meter("0000", "0001", "")) == "<accepted>");            // ADD, KBPS, no bands
    CHECK(refusal(meter("0000", "0002", "")) == "<accepted>");            // ADD, PKTPS
    CHECK(refusal(meter("0003", "0001", "")) == "OFPMMFC_BAD_COMMAND");   // command 3
    // Neither KBPS nor PKTPS: accepted at this layer. See the comment in decode.cpp - ovs-0145
    // carries flags 0 and Open vSwitch reads past them to the band, so refusing it here would be
    // stricter than the reference.
    CHECK(refusal(meter("0000", "0000", "")) == "<accepted>");
    CHECK(refusal(meter("0000", "0003", "")) == "OFPMMFC_BAD_FLAGS");     // both
    CHECK(refusal(meter("0000", "0010", "")) == "OFPMMFC_BAD_FLAGS");     // a bit above 3
    CHECK(refusal(meter("0000", "0001", "0001001000000064000003e800000000")) == "<accepted>");  // DROP
    CHECK(refusal(meter("0000", "0001", "0002001000000064000003e802000000")) == "<accepted>");  // DSCP
    CHECK(refusal(meter("0000", "0001", "0009001000000064000003e800000000")) == "OFPMMFC_BAD_BAND");
    CHECK(refusal(meter("0000", "0001", "00010004")) == "OFPMMFC_BAD_BAND");  // band len 4
}

TEST_CASE("the message types this decoder knows, and the ones it does not", "[openflow]") {
    CHECK(is_known_type(0));
    CHECK(is_known_type(29));   // OFPT_METER_MOD, the last type in 1.3
    CHECK_FALSE(is_known_type(30));  // OFPT_TABLE_FEATURES etc. arrived in 1.4
    CHECK(to_string(MsgType::FlowMod) == "OFPT_FLOW_MOD");
    CHECK(refusal(msg(30, "")) == "OFPBRC_BAD_TYPE");  // type 30 on a 1.3 header
    CHECK(err_symbol(ErrType::BadRequest, 6) == "OFPBRC_BAD_LEN");
    CHECK(err_symbol(ErrType::MeterModFailed, 8) == "OFPMMFC_BAD_BAND");
}

TEST_CASE("a message with no body decodes to an empty body, not an error", "[openflow]") {
    for (const char* hex : {"040000080000000a", "040200080000000a", "040300080000000a",
                            "040500080000000a", "041400080000000a", "041500080000000a"}) {
        const auto bytes = unhex(hex);
        const auto r = decode(bytes);
        INFO(hex << ": " << (r.has_value() ? std::string{} : r.error().str()));
        REQUIRE(r.has_value());
        CHECK(r->header.xid == 10);
        const auto* o = r->get<Opaque>();
        REQUIRE(o != nullptr);
        CHECK(o->body.empty());
    }
}

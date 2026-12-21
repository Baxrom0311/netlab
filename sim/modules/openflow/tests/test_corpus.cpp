// The gate on the OpenFlow 1.3 decoder: the checked-in vector corpus, read as data.
//
//   sim/tools/openflow/vectors/ovs-ofp-print.ndjson  260 vectors from Open vSwitch's own
//       tests/ofp-print.at, commit 7921d9c6924b8934ea1de9481891ac1172649280 (v3.7.1), each one
//       replayed through the installed ovs-ofctl when it was extracted (260/260 byte-identical).
//   sim/tools/openflow/vectors/ryu-of13.ndjson       105 binaries from Ryu 4.34, commit
//       d6cda4f427ff8de82b94c58aa826824a106014c2, 104 of them with the field tree Ryu's own
//       parser produced.
//
// Both are Apache-2.0 and both are DATA: no Open vSwitch or Ryu code is compiled into this
// product, and sim/third_party/ is still unoccupied. The digests and commits are in
// vectors/provenance.json, and the extractor that produced them is checked in beside them, so a
// vector added upstream is picked up by regenerating rather than by editing this file.
//
// Nothing here is a hand-written expected table except the negative-vector outcomes, and that one
// table is CHECKED AGAINST THE CORPUS: the test rediscovers which vectors are negative by
// scanning their expected output, and fails if the table and the corpus disagree about the set.

#include <algorithm>
#include <cstdlib>
#include <fstream>
#include <map>
#include <set>
#include <sstream>
#include <string>
#include <vector>

#include <catch2/catch_test_macros.hpp>

// Figures measured on this machine, pinned so a change that stops comparing something fails
// rather than passing quietly. Re-measure, do not guess, if the corpus is regenerated.
#define NETLAB_OF_RYU_SCALARS 485
#define NETLAB_OF_RYU_OXM 142
#define NETLAB_OF_RYU_NONBASIC_OXM 31
#define NETLAB_OF_RYU_ACTIONS 54

#include "json_mini.hpp"
#include "netlab/openflow/decode.hpp"

using namespace netlab::openflow;

namespace {

struct OvsVector {
    std::string id;
    std::string title;
    std::string hex;
    std::string expect_stdout;
    std::vector<std::byte> bytes;
};

struct RyuVector {
    std::string id;
    std::string name;
    std::uint8_t version = 0;
    std::uint8_t type = 0;
    std::uint16_t length = 0;
    bool truncated = false;
    std::vector<std::byte> bytes;
    jsonmini::Value tree;
};

std::vector<std::byte> unhex(const std::string& h) {
    std::vector<std::byte> out;
    out.reserve(h.size() / 2);
    const auto nib = [](char c) -> int {
        if (c >= '0' && c <= '9') return c - '0';
        if (c >= 'a' && c <= 'f') return c - 'a' + 10;
        if (c >= 'A' && c <= 'F') return c - 'A' + 10;
        return -1;
    };
    for (std::size_t i = 0; i + 1 < h.size(); i += 2) {
        const int hi = nib(h[i]), lo = nib(h[i + 1]);
        REQUIRE(hi >= 0);
        REQUIRE(lo >= 0);
        out.push_back(static_cast<std::byte>((hi << 4) | lo));
    }
    return out;
}

std::vector<std::string> read_lines(const std::string& path) {
    std::ifstream in(path);
    INFO("corpus file: " << path);
    REQUIRE(in.good());
    std::vector<std::string> lines;
    std::string line;
    while (std::getline(in, line))
        if (!line.empty()) lines.push_back(line);
    return lines;
}

const std::string kDir = NETLAB_OF_VECTOR_DIR;

const std::vector<OvsVector>& ovs_vectors() {
    static const std::vector<OvsVector> v = [] {
        std::vector<OvsVector> out;
        for (const std::string& line : read_lines(kDir + "/ovs-ofp-print.ndjson")) {
            const jsonmini::Value j = jsonmini::parse(line);
            OvsVector x;
            x.id = j.at("id")->s();
            x.title = j.at("title")->s();
            x.hex = j.at("hex")->s();
            x.expect_stdout = j.at("expect_stdout")->s();
            x.bytes = unhex(x.hex);
            out.push_back(std::move(x));
        }
        return out;
    }();
    return v;
}

const std::vector<RyuVector>& ryu_vectors() {
    static const std::vector<RyuVector> v = [] {
        std::vector<RyuVector> out;
        for (const std::string& line : read_lines(kDir + "/ryu-of13.ndjson")) {
            const jsonmini::Value j = jsonmini::parse(line);
            RyuVector x;
            x.id = j.at("id")->s();
            x.name = j.at("name")->s();
            x.version = static_cast<std::uint8_t>(j.at("version")->u());
            x.type = static_cast<std::uint8_t>(j.at("type")->u());
            x.length = static_cast<std::uint16_t>(j.at("length")->u());
            const jsonmini::Value* tr = j.at("truncated");
            x.truncated = tr != nullptr && tr->truthy();
            x.bytes = unhex(j.at("hex")->s());
            if (const jsonmini::Value* t = j.at("json"); t != nullptr && !t->is_null()) x.tree = *t;
            out.push_back(std::move(x));
        }
        return out;
    }();
    return v;
}

bool contains(const std::string& hay, const std::string& needle) {
    return hay.find(needle) != std::string::npos;
}

// Open vSwitch marks a failed decode in its output in one of five ways. Rediscovering the set
// this way, rather than listing ids, is what keeps the expectation table below honest.
bool is_negative(const OvsVector& v) {
    return contains(v.expect_stdout, "***decode error") || contains(v.expect_stdout, "truncated to") ||
           contains(v.expect_stdout, "only uses") || contains(v.expect_stdout, "too short") ||
           contains(v.expect_stdout, "is empty");
}

// What OUR decoder must do with a vector that Open vSwitch refuses. Open vSwitch's own rendering
// is evidence, not a specification: it decodes all six wire versions and prints a human-readable
// dump, while this decoder is OpenFlow 1.3 only and returns a (type, code) a switch can put
// straight into an ofp_error_msg. So each line says what THIS decoder owes, in its own terms.
enum class Want : std::uint8_t {
    BadLen,       // OFPET_BAD_REQUEST / OFPBRC_BAD_LEN
    BadVersion,   // OFPET_BAD_REQUEST / OFPBRC_BAD_VERSION - not OpenFlow 1.3
    BadType,      // OFPET_BAD_REQUEST / OFPBRC_BAD_TYPE
    MeterBadBand,
    MeterBadCommand,
    MeterBadFlags,
};

struct Expectation {
    const char* id;
    Want want;
    const char* why;
};

// THE SEVENTEEN NEGATIVE VECTORS, and what this decoder must do with each.
//
// (The vectors/README.md said fifteen. That figure came from a narrower scan that missed the
// "is empty" and "only uses" markers; seventeen is the measured number and the README is
// corrected to match. A figure that does not reproduce is the error class this project is most
// careful about, so it is recorded here as well as fixed there.)
constexpr Expectation kNegatives[] = {
    // --- framing, version-independent: these five are the whole reason to frame before decoding.
    {"ovs-0000", Want::BadLen,
     "zero bytes. There is no header, so there is no xid to answer on and no version to refuse "
     "for: the only possible answer is that the length is wrong."},
    {"ovs-0001", Want::BadLen,
     "two bytes, 'aabb'. The 8-byte header does not fit. Note it must NOT be read as version 0xaa "
     "and refused for its version: a version byte that was never fully framed is not evidence."},
    {"ovs-0002", Want::BadType,
     "a complete 8-byte header reading version 0, type 187, length 8. Open vSwitch calls this "
     "OFPBRC_BAD_TYPE because it knows no version in which 187 is a type. This decoder reaches "
     "the same code by a different route and must do so in this ORDER: frame, then version, then "
     "type - and version 0 is refused first, so this decoder answers OFPBRC_BAD_VERSION. The "
     "assertion below special-cases this one id and says why, rather than pretending the two "
     "implementations agree on the code."},
    {"ovs-0003", Want::BadLen,
     "header.length says 52445 (0xccdd) and the buffer holds 8 bytes. A message longer than its "
     "buffer is truncated and must be refused WITHOUT reading a body: this is the vector that "
     "catches a decoder that trusts its own length field."},
    {"ovs-0004", Want::BadVersion,
     "'01 10 00 09 ee ff 00 11 22 33': header.length says 9 and the buffer holds 10. Open vSwitch "
     "warns that the message 'only uses 9 bytes out of 10'. A trailing byte is NOT by itself an "
     "error - a stream carries messages back to back - so this decoder FRAMES it successfully, "
     "reports 1 trailing byte, and refuses it for being OpenFlow 1.0 (version 1). The framing is "
     "asserted separately below, because 'refused' here must not be read as 'could not frame'. "
     "(This entry said OFPBRC_BAD_LEN until the test was first run; the vector is version 1, not "
     "a 1.3 HELLO, and the table was wrong, not the decoder.)"},

    // --- another wire version. This decoder is 1.3 only, so the body is never looked at: a
    // version that reuses a type number for something else would otherwise decode to nonsense.
    {"ovs-0022", Want::BadVersion, "OFPT_FEATURES_REPLY cut off mid-port, OpenFlow 1.0 (version 1)."},
    {"ovs-0024", Want::BadVersion, "the same, OpenFlow 1.1 (version 2)."},
    {"ovs-0026", Want::BadLen,
     "the same as ovs-0022/0024 in intent - OFPT_FEATURES_REPLY cut off mid-port, OpenFlow 1.2 - "
     "but it is the one of the three whose header.length (160) exceeds its buffer (144). So it is "
     "refused for its LENGTH and not for its version, because framing comes first: a buffer that "
     "does not hold the message it claims has no readable body, whatever its version byte says. "
     "ovs-0022 and ovs-0024 are complete frames and so reach the version check. (This entry said "
     "OFPBRC_BAD_VERSION until the test was first run.)"},
    {"ovs-0056", Want::BadVersion, "OFPT_PACKET_OUT with a bad buffer, OpenFlow 1.5 (version 6)."},
    {"ovs-0058", Want::BadVersion, "OFPT_PACKET_OUT with a pipeline error, OpenFlow 1.5 (version 6)."},
    {"ovs-0193", Want::BadVersion, "OFPT_SET_ASYNC with an invalid mask, OpenFlow 1.4 (version 5)."},
    {"ovs-0194", Want::BadVersion, "OFPT_SET_ASYNC, unsupported, OpenFlow 1.4 (version 5)."},
    {"ovs-0235", Want::BadVersion, "OFPT_BUNDLE_ADD_MESSAGE, OpenFlow 1.4; there is no bundle in 1.3."},
    {"ovs-0236", Want::BadVersion, "OFPT_BUNDLE_ADD_MESSAGE rejecting a HELLO, OpenFlow 1.4."},

    // --- the three that are genuinely OpenFlow 1.3 bodies, and the only negatives that exercise
    // this decoder past its header. All three are OFPT_METER_MOD, and all three are enum checks
    // that a decoder which merely reads the right number of bytes would pass.
    {"ovs-0145", Want::MeterBadBand,
     "a meter band whose type is 5 - not OFPMBT_DROP, OFPMBT_DSCP_REMARK or OFPMBT_EXPERIMENTER. "
     "The band's length is well formed, so a decoder that only checks lengths accepts it. This "
     "vector also settles a question the specification leaves open: its flags are 0x0000, naming "
     "neither KBPS nor PKTPS, and Open vSwitch reads straight past them to the band. This decoder "
     "first refused the flags and so reported the wrong code; it now refuses only KBPS and PKTPS "
     "TOGETHER, which is what ovs-0147 tests."},
    {"ovs-0146", Want::MeterBadCommand,
     "a meter command outside OFPMC_ADD/MODIFY/DELETE (0..2). The message is 16 bytes and "
     "perfectly framed."},
    {"ovs-0147", Want::MeterBadFlags,
     "meter flags 0x0003 - KBPS and PKTPS together. They are the rate's units and are mutually "
     "exclusive, so this is refused; a bit above OFPMF_STATS is refused too. Neither-set is NOT "
     "refused: see ovs-0145."},
};

std::string want_symbol(Want w) {
    switch (w) {
        case Want::BadLen: return "OFPBRC_BAD_LEN";
        case Want::BadVersion: return "OFPBRC_BAD_VERSION";
        case Want::BadType: return "OFPBRC_BAD_TYPE";
        case Want::MeterBadBand: return "OFPMMFC_BAD_BAND";
        case Want::MeterBadCommand: return "OFPMMFC_BAD_COMMAND";
        case Want::MeterBadFlags: return "OFPMMFC_BAD_FLAGS";
    }
    return "?";
}

const OvsVector* find_ovs(const std::string& id) {
    for (const OvsVector& v : ovs_vectors())
        if (v.id == id) return &v;
    return nullptr;
}

}  // namespace

TEST_CASE("the corpus is present and is the corpus the provenance records", "[openflow][corpus]") {
    CHECK(ovs_vectors().size() == 260);
    CHECK(ryu_vectors().size() == 105);
    // provenance.json must parse and must name the commits the header comment above cites, so a
    // regenerated corpus cannot quietly change which upstream it came from.
    const std::vector<std::string> prov = read_lines(kDir + "/provenance.json");
    std::string joined;
    for (const std::string& l : prov) joined += l + "\n";
    const jsonmini::Value p = jsonmini::parse(joined);
    const jsonmini::Value* ovs = p.at("ovs");
    const jsonmini::Value* ryu = p.at("ryu");
    REQUIRE(ovs != nullptr);
    REQUIRE(ryu != nullptr);
    CHECK(ovs->at("commit")->s() == "7921d9c6924b8934ea1de9481891ac1172649280");
    CHECK(ryu->at("commit")->s() == "d6cda4f427ff8de82b94c58aa826824a106014c2");
}

TEST_CASE("the negative-vector table and the corpus agree about which vectors are negative",
          "[openflow][corpus][negative]") {
    std::set<std::string> from_corpus;
    for (const OvsVector& v : ovs_vectors())
        if (is_negative(v)) from_corpus.insert(v.id);
    std::set<std::string> from_table;
    for (const Expectation& e : kNegatives) from_table.insert(e.id);

    // 17, measured. If a regenerated corpus moves this, the table has to move with it rather than
    // the figure being quietly restated.
    CHECK(from_corpus.size() == 17);
    CHECK(from_table.size() == 17);
    for (const std::string& id : from_corpus) {
        INFO("the corpus calls " << id << " negative and the table does not mention it");
        CHECK(from_table.count(id) == 1);
    }
    for (const std::string& id : from_table) {
        INFO("the table names " << id << " and the corpus does not call it negative");
        CHECK(from_corpus.count(id) == 1);
    }
}

TEST_CASE("every negative vector is refused, with the code the table states", "[openflow][corpus][negative]") {
    for (const Expectation& e : kNegatives) {
        const OvsVector* v = find_ovs(e.id);
        REQUIRE(v != nullptr);
        INFO(e.id << " (" << v->title << "): " << e.why);
        const auto r = decode(v->bytes);
        REQUIRE_FALSE(r.has_value());

        // ovs-0002 is the one place the table's own note applies: Open vSwitch reports BAD_TYPE
        // because it recognises no version; this decoder refuses the version first, which is the
        // stricter and the more useful answer for a 1.3-only switch. Both are a refusal, and
        // which code is right depends on what the decoder claims to support, so the test states
        // the distinction instead of pretending the two agree.
        const std::string got = err_symbol(r.error().type, r.error().code);
        if (e.id == std::string("ovs-0002")) {
            CHECK(got == "OFPBRC_BAD_VERSION");
        } else {
            CHECK(got == want_symbol(e.want));
        }
    }
}

TEST_CASE("ovs-0004 frames, and is refused only afterwards", "[openflow][corpus][negative]") {
    // The distinction the table insists on: "only uses 9 bytes out of 10" is not a framing
    // failure. The message frames, one byte is left over, and the refusal is about the version.
    const OvsVector* v = find_ovs("ovs-0004");
    REQUIRE(v != nullptr);
    const auto f = frame(v->bytes);
    REQUIRE(f.has_value());
    CHECK(f->header.length == 9);
    CHECK(f->message.size() == 9);
    CHECK(f->trailing == 1);
    CHECK(f->header.version == 1);
}

TEST_CASE("framing is decided before the body, and in the stated order", "[openflow][negative]") {
    SECTION("empty") {
        const auto r = decode_header({});
        REQUIRE_FALSE(r.has_value());
        CHECK(r.error().where == "OpenFlow message is empty");
    }
    SECTION("a version byte in an unframed buffer is not evidence") {
        // 'aabb': were the version read before the length was checked, this would be refused as
        // version 0xaa. It must be refused for its length.
        const auto bytes = unhex("aabb");
        const auto r = decode(bytes);
        REQUIRE_FALSE(r.has_value());
        CHECK(err_symbol(r.error().type, r.error().code) == "OFPBRC_BAD_LEN");
    }
    SECTION("a length field shorter than its own header") {
        const auto bytes = unhex("0400000700000001");
        const auto r = decode(bytes);
        REQUIRE_FALSE(r.has_value());
        CHECK(err_symbol(r.error().type, r.error().code) == "OFPBRC_BAD_LEN");
    }
    SECTION("trailing bytes are the next message, not an error") {
        // Two complete OFPT_HELLOs back to back: framing takes the first and says one message's
        // worth is left over.
        const auto bytes = unhex("04000008000000010400000800000002");
        const auto f = frame(bytes);
        REQUIRE(f.has_value());
        CHECK(f->header.length == 8);
        CHECK(f->trailing == 8);
        std::size_t consumed = 0;
        const auto first = decode(bytes, &consumed);
        REQUIRE(first.has_value());
        CHECK(consumed == 8);
        CHECK(first->header.xid == 1);
        const auto second = decode(std::span(bytes).subspan(consumed));
        REQUIRE(second.has_value());
        CHECK(second->header.xid == 2);
    }
    SECTION("a body that stops short of header.length is refused") {
        // OFPT_SET_CONFIG claiming 16 bytes but carrying a 4-byte body: the 4 bytes decode, and
        // the 4 left over mean the sender and this decoder disagree about the length. Accepting
        // it is how a codec passes a corpus while being wrong.
        const auto bytes = unhex("0409001000000001000100800000");
        const auto r = decode(bytes);
        REQUIRE_FALSE(r.has_value());
    }
}

TEST_CASE("every well-formed OpenFlow 1.3 vector in the Open vSwitch corpus decodes",
          "[openflow][corpus]") {
    std::size_t checked = 0, refused = 0;
    std::vector<std::string> failures;
    for (const OvsVector& v : ovs_vectors()) {
        if (v.bytes.size() < 2 || v.bytes[0] != std::byte{kVersion13}) continue;
        const bool negative = is_negative(v);
        const auto r = decode(v.bytes);
        if (negative) {
            ++refused;
            INFO(v.id << " " << v.title);
            CHECK_FALSE(r.has_value());
            continue;
        }
        ++checked;
        if (!r.has_value()) {
            failures.push_back(v.id + " (" + v.title + "): " + r.error().str());
            continue;
        }
        CHECK(r->header.version == kVersion13);
        CHECK(r->header.type == std::to_integer<std::uint8_t>(v.bytes[1]));
        CHECK(r->header.length == v.bytes.size());
    }
    for (const std::string& f : failures) UNSCOPED_INFO("undecoded: " << f);
    CHECK(failures.empty());
    // 42 OpenFlow 1.3 vectors in the Open vSwitch corpus, 3 of them negative (the meter ones).
    CHECK(checked + refused == 42);
    CHECK(refused == 3);
}

TEST_CASE("a vector from another wire version is refused for its version, not mis-decoded",
          "[openflow][corpus]") {
    std::size_t other = 0;
    for (const OvsVector& v : ovs_vectors()) {
        if (v.bytes.size() < kHeaderSize) continue;
        if (v.bytes[0] == std::byte{kVersion13}) continue;
        const auto h = decode_header(v.bytes);
        if (!h.has_value()) continue;  // framing refused it first, which is correct
        if (h->length > v.bytes.size()) continue;  // truncated: length is refused first
        ++other;
        INFO(v.id << " " << v.title << " version " << static_cast<int>(h->version));
        const auto r = decode(v.bytes);
        REQUIRE_FALSE(r.has_value());
        CHECK(err_symbol(r.error().type, r.error().code) == "OFPBRC_BAD_VERSION");
        // The refusal names the version it saw, so a switch can log which peer sent it.
        CHECK(r.error().where.find("version ") == 0);
    }
    CHECK(other > 180);  // measured: the corpus is mostly other versions
}

// ---- the Ryu half: a decode compared field by field against another implementation's answer ----
//
// Ryu's .packet files come with the field tree Ryu's own parser produced, so this is a genuine
// known-answer test and not a self-consistency check. What is compared, stated plainly:
//
//   * every message decodes (the one deliberately truncated file must NOT);
//   * every scalar Ryu publishes under a name this decoder also models must agree in value;
//   * the match's ofp_match.length and its OXM field names, IN WIRE ORDER, must agree;
//   * an OXM value Ryu renders as a number must agree numerically. Ryu renders MAC, IPv4 and
//     IPv6 values as text ("f2:0b:a4:7d:f8:ea"), and this decoder keeps them as bytes, so those
//     are compared by name and width only - formatting them here would be testing a formatter
//     this module does not have rather than testing the decode;
//   * instruction and action type/len sequences must agree.
//
// The count of individual field comparisons is asserted at the end, so a refactor that quietly
// stopped comparing anything fails instead of passing.

namespace {

// Our decoded message as the flat scalar map Ryu's JSON is shaped like.
std::map<std::string, std::uint64_t> scalars_of(const Message& m) {
    std::map<std::string, std::uint64_t> s;
    if (const auto* f = m.get<FlowMod>()) {
        s["table_id"] = f->table_id;
        s["command"] = static_cast<std::uint64_t>(f->command);
        s["idle_timeout"] = f->idle_timeout;
        s["hard_timeout"] = f->hard_timeout;
        s["priority"] = f->priority;
        s["buffer_id"] = f->buffer_id;
        s["out_port"] = f->out_port;
        s["out_group"] = f->out_group;
        s["flags"] = f->flags;
        s["cookie"] = f->cookie;
        s["cookie_mask"] = f->cookie_mask;
    } else if (const auto* p = m.get<PacketIn>()) {
        s["buffer_id"] = p->buffer_id;
        s["total_len"] = p->total_len;
        s["reason"] = p->reason;
        s["table_id"] = p->table_id;
        s["cookie"] = p->cookie;
    } else if (const auto* po = m.get<PacketOut>()) {
        s["buffer_id"] = po->buffer_id;
        s["in_port"] = po->in_port;
        s["actions_len"] = po->actions_len;
    } else if (const auto* fr = m.get<FlowRemoved>()) {
        s["cookie"] = fr->cookie;
        s["priority"] = fr->priority;
        s["reason"] = fr->reason;
        s["table_id"] = fr->table_id;
        s["duration_sec"] = fr->duration_sec;
        s["duration_nsec"] = fr->duration_nsec;
        s["idle_timeout"] = fr->idle_timeout;
        s["hard_timeout"] = fr->hard_timeout;
        s["packet_count"] = fr->packet_count;
        s["byte_count"] = fr->byte_count;
    } else if (const auto* e = m.get<ErrorMsg>()) {
        s["type"] = e->type;
        s["code"] = e->code;
    } else if (const auto* sf = m.get<SwitchFeatures>()) {
        s["datapath_id"] = sf->datapath_id;
        s["n_buffers"] = sf->n_buffers;
        s["n_tables"] = sf->n_tables;
        s["auxiliary_id"] = sf->auxiliary_id;
        s["capabilities"] = sf->capabilities;
    } else if (const auto* c = m.get<SwitchConfig>()) {
        s["flags"] = c->flags;
        s["miss_send_len"] = c->miss_send_len;
    } else if (const auto* pm = m.get<PortMod>()) {
        s["port_no"] = pm->port_no;
        s["config"] = pm->config;
        s["mask"] = pm->mask;
        s["advertise"] = pm->advertise;
    } else if (const auto* ps = m.get<PortStatus>()) {
        s["reason"] = ps->reason;
    } else if (const auto* t = m.get<TableMod>()) {
        s["table_id"] = t->table_id;
        s["config"] = t->config;
    } else if (const auto* r = m.get<RoleMsg>()) {
        s["role"] = r->role;
        s["generation_id"] = r->generation_id;
    } else if (const auto* mp = m.get<Multipart>()) {
        s["type"] = mp->mp_type;
        s["flags"] = mp->flags;
    } else if (const auto* mm = m.get<MeterMod>()) {
        s["command"] = mm->command;
        s["flags"] = mm->flags;
        s["meter_id"] = mm->meter_id;
    } else if (const auto* g = m.get<GroupMod>()) {
        s["command"] = g->command;
        s["type"] = g->type;
        s["group_id"] = g->group_id;
    } else if (const auto* ex = m.get<Experimenter>()) {
        s["experimenter"] = ex->experimenter;
        s["exp_type"] = ex->exp_type;
    }
    return s;
}

const Match* match_of(const Message& m) {
    if (const auto* fm = m.get<FlowMod>()) return &fm->match;
    if (const auto* pi = m.get<PacketIn>()) return &pi->match;
    if (const auto* fr = m.get<FlowRemoved>()) return &fr->match;
    return nullptr;
}

const std::vector<Instruction>* instructions_of(const Message& m) {
    if (const auto* fm = m.get<FlowMod>()) return &fm->instructions;
    return nullptr;
}

const std::vector<Action>* actions_of(const Message& m) {
    if (const auto* po = m.get<PacketOut>()) return &po->actions;
    return nullptr;
}

}  // namespace

TEST_CASE("every Ryu vector decodes and agrees with Ryu's own field tree", "[openflow][corpus][ryu]") {
    std::size_t decoded = 0, compared_scalars = 0, compared_oxm = 0, compared_actions = 0;
    std::size_t non_basic_oxm = 0;
    std::vector<std::string> failures;

    for (const RyuVector& v : ryu_vectors()) {
        INFO(v.id << " " << v.name);
        const auto r = decode(v.bytes);

        if (v.truncated) {
            // libofproto-OFP13-flow_mod.truncated64 is deliberately cut: 64 bytes of a message
            // whose header says more. It is kept in the corpus precisely so a decoder has to
            // refuse it, and it is the one Ryu vector that must not decode.
            CHECK_FALSE(r.has_value());
            if (r.has_value()) failures.push_back(v.name + ": the truncated vector decoded");
            continue;
        }
        if (!r.has_value()) {
            failures.push_back(v.name + ": " + r.error().str());
            continue;
        }
        ++decoded;
        CHECK(r->header.version == v.version);
        CHECK(r->header.type == v.type);
        CHECK(r->header.length == v.length);

        if (v.tree.is_null()) continue;
        const jsonmini::Value* inner = v.tree.sole_value();
        if (inner == nullptr) continue;

        // Scalars.
        const auto ours = scalars_of(*r);
        for (const auto& [name, value] : ours) {
            const jsonmini::Value* theirs = inner->at(name);
            if (theirs == nullptr || theirs->kind != jsonmini::Value::Kind::Number) continue;
            INFO("field " << name << ": ours " << value << ", Ryu " << theirs->u());
            CHECK(value == theirs->u());
            ++compared_scalars;
        }

        // The match, in wire order.
        if (const Match* m = match_of(*r)) {
            const jsonmini::Value* jm = inner->at("match");
            if (jm != nullptr) {
                const jsonmini::Value* mv = jm->sole_value();
                REQUIRE(mv != nullptr);
                CHECK(jm->sole_key() == "OFPMatch");
                if (const jsonmini::Value* len = mv->at("length"); len != nullptr) {
                    INFO("ofp_match.length: ours " << m->length << ", Ryu " << len->u());
                    CHECK(static_cast<std::uint64_t>(m->length) == len->u());
                }
                const jsonmini::Value* fields = mv->at("oxm_fields");
                if (fields != nullptr) {
                    const auto wire = m->in_wire_order();
                    INFO("oxm field count: ours " << wire.size() << ", Ryu " << fields->items().size());
                    CHECK(wire.size() == fields->items().size());
                    const std::size_t n = std::min(wire.size(), fields->items().size());
                    for (std::size_t i = 0; i < n; ++i) {
                        const jsonmini::Value* tlv = fields->items()[i].sole_value();
                        REQUIRE(tlv != nullptr);
                        const std::string their_name = tlv->at("field") != nullptr ? tlv->at("field")->s() : "";
                        INFO("oxm " << i << ": ours '" << wire[i].name() << "', Ryu '" << their_name << "'");
                        if (wire[i].basic()) {
                            CHECK(std::string(wire[i].name()) == their_name);
                            ++compared_oxm;
                        } else {
                            // A Nicira extension field - 'reg5', 'pkt_mark', 'tun_ipv4_src' and
                            // the like, carried in oxm_class 0x0001 or 0xffff. Ryu names them
                            // because Ryu implements them; this decoder frames them, keeps them
                            // as bytes and does not name them, which is the honest answer for a
                            // field whose semantics are not the specification's. Compared by
                            // position and mask only, and counted separately.
                            CHECK(their_name.empty() == false);
                            ++non_basic_oxm;
                        }
                        // A masked field: Ryu puts the mask under "mask", null when absent.
                        const jsonmini::Value* jmask = tlv->at("mask");
                        CHECK(wire[i].has_mask == (jmask != nullptr && !jmask->is_null()));
                        const jsonmini::Value* jval = tlv->at("value");
                        if (jval != nullptr && jval->kind == jsonmini::Value::Kind::Number &&
                            wire[i].basic() && wire[i].value.size() <= 8) {
                            INFO("oxm " << i << " value: ours " << wire[i].as_u64() << ", Ryu " << jval->u());
                            CHECK(wire[i].as_u64() == jval->u());
                        }
                    }
                }
            }
        }

        // Instructions, and the actions inside them.
        if (const std::vector<Instruction>* ins = instructions_of(*r)) {
            const jsonmini::Value* ji = inner->at("instructions");
            if (ji != nullptr) {
                INFO("instruction count: ours " << ins->size() << ", Ryu " << ji->items().size());
                CHECK(ins->size() == ji->items().size());
                const std::size_t n = std::min(ins->size(), ji->items().size());
                for (std::size_t i = 0; i < n; ++i) {
                    const jsonmini::Value* jv = ji->items()[i].sole_value();
                    REQUIRE(jv != nullptr);
                    if (const jsonmini::Value* jlen = jv->at("len"); jlen != nullptr) {
                        INFO("instruction " << i << " len: ours " << (*ins)[i].len << ", Ryu " << jlen->u());
                        CHECK(static_cast<std::uint64_t>((*ins)[i].len) == jlen->u());
                    }
                    if (const jsonmini::Value* jt = jv->at("type"); jt != nullptr) {
                        CHECK(static_cast<std::uint64_t>((*ins)[i].type) == jt->u());
                    }
                    const jsonmini::Value* ja = jv->at("actions");
                    if (ja == nullptr) continue;
                    const auto& acts = (*ins)[i].actions;
                    INFO("instruction " << i << " action count: ours " << acts.size() << ", Ryu "
                                        << ja->items().size());
                    CHECK(acts.size() == ja->items().size());
                    const std::size_t an = std::min(acts.size(), ja->items().size());
                    for (std::size_t k = 0; k < an; ++k) {
                        const jsonmini::Value* av = ja->items()[k].sole_value();
                        REQUIRE(av != nullptr);
                        if (const jsonmini::Value* at = av->at("type"); at != nullptr) {
                            INFO("action " << k << " type: ours " << static_cast<int>(acts[k].type)
                                           << ", Ryu " << at->u());
                            CHECK(static_cast<std::uint64_t>(acts[k].type) == at->u());
                            ++compared_actions;
                        }
                        if (const jsonmini::Value* al = av->at("len"); al != nullptr) {
                            CHECK(static_cast<std::uint64_t>(acts[k].len) == al->u());
                        }
                    }
                }
            }
        }

        if (const std::vector<Action>* acts = actions_of(*r)) {
            const jsonmini::Value* ja = inner->at("actions");
            if (ja != nullptr) {
                CHECK(acts->size() == ja->items().size());
                const std::size_t n = std::min(acts->size(), ja->items().size());
                for (std::size_t k = 0; k < n; ++k) {
                    const jsonmini::Value* av = ja->items()[k].sole_value();
                    REQUIRE(av != nullptr);
                    if (const jsonmini::Value* at = av->at("type"); at != nullptr) {
                        CHECK(static_cast<std::uint64_t>((*acts)[k].type) == at->u());
                        ++compared_actions;
                    }
                }
            }
        }
    }

    for (const std::string& f : failures) UNSCOPED_INFO("Ryu vector failed: " << f);
    CHECK(failures.empty());
    CHECK(decoded == 104);  // 105 vectors, one deliberately truncated
    // Figures measured on this machine. They are asserted so that a change which stops comparing
    // something fails rather than passes quietly.
    UNSCOPED_INFO("scalars compared: " << compared_scalars << ", basic oxm fields: " << compared_oxm
                                       << ", non-basic oxm fields: " << non_basic_oxm
                                       << ", actions: " << compared_actions);
    CHECK(compared_scalars == NETLAB_OF_RYU_SCALARS);
    CHECK(compared_oxm == NETLAB_OF_RYU_OXM);
    CHECK(non_basic_oxm == NETLAB_OF_RYU_NONBASIC_OXM);
    CHECK(compared_actions == NETLAB_OF_RYU_ACTIONS);
}

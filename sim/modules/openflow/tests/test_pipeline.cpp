// The pipeline: table miss, instruction order, the action set, the reserved output ports, and
// every refusal this switch makes rather than approximating.
//
// The table-miss case is first because it is the one the specification CHANGED. OpenFlow 1.0 had
// a per-table miss configuration whose usual setting sent the packet to the controller; 1.3 §5.4
// makes the table-miss flow entry an ordinary entry that "does not exist by default", and "If the
// table-miss flow entry does not exist, by default packets unmatched by flow entries are dropped".
// A 1.0-shaped implementation sends a packet-in where a 1.3 one drops, so that is what these
// tests pin.
#include <catch2/catch_test_macros.hpp>

#include <map>

#include "netlab/openflow/pipeline.hpp"

using namespace netlab::openflow;

namespace {

constexpr TimeNs kSec = 1000000000ULL;

std::vector<std::byte> be(std::uint64_t v, std::size_t width) {
    std::vector<std::byte> out(width);
    for (std::size_t i = 0; i < width; ++i)
        out[width - 1 - i] = static_cast<std::byte>((v >> (8 * i)) & 0xff);
    return out;
}

OxmTlv tlv(OxmField f, std::uint64_t value) {
    OxmTlv t;
    t.oxm_class = OxmClass::OpenFlowBasic;
    t.field = static_cast<std::uint8_t>(f);
    t.value = be(value, oxm_field_width(f));
    return t;
}

Match match_of(std::initializer_list<OxmTlv> tlvs) {
    Match m;
    for (const OxmTlv& t : tlvs) {
        const std::uint32_t key = (static_cast<std::uint32_t>(t.oxm_class) << 16) |
                                  (static_cast<std::uint32_t>(t.field) << 1) | (t.has_mask ? 1u : 0u);
        m.fields.emplace(key, t);
        m.wire_order.push_back(key);
    }
    return m;
}

Action output(std::uint32_t port, std::uint16_t max_len = 0) {
    Action a;
    a.type = ActionType::Output;
    a.port = port;
    a.max_len = max_len;
    return a;
}

Instruction apply(std::vector<Action> as) {
    Instruction i;
    i.type = InstructionType::ApplyActions;
    i.actions = std::move(as);
    return i;
}

Instruction write(std::vector<Action> as) {
    Instruction i;
    i.type = InstructionType::WriteActions;
    i.actions = std::move(as);
    return i;
}

Instruction goto_table(std::uint8_t id) {
    Instruction i;
    i.type = InstructionType::GotoTable;
    i.table_id = id;
    return i;
}

FlowEntry entry(std::uint16_t priority, Match m, std::vector<Instruction> ins,
                std::uint64_t cookie = 0) {
    FlowEntry e;
    e.priority = priority;
    e.match = std::move(m);
    e.instructions = std::move(ins);
    e.cookie = cookie;
    return e;
}

PipelineContext ctx_with(std::uint32_t in_port,
                         std::initializer_list<std::pair<OxmField, std::uint64_t>> fs) {
    PipelineContext c;
    c.in_port = in_port;
    c.byte_count = 64;
    put_field(c.fields, OxmField::InPort, in_port);
    for (const auto& [f, v] : fs) put_field(c.fields, f, v);
    return c;
}

std::map<std::uint8_t, FlowTable> one_table() {
    std::map<std::uint8_t, FlowTable> t;
    t.emplace(0, FlowTable{0});
    return t;
}

const std::map<std::uint32_t, bool> kFourPorts{{1, false}, {2, false}, {3, false}, {4, false}};

}  // namespace

// =================================================================================================
// 5.4  the table miss
// =================================================================================================

TEST_CASE("a table miss drops by default, and that is the 1.3 answer not the 1.0 one",
          "[openflow][pipeline][miss]") {
    auto tables = one_table();
    PipelineContext ctx = ctx_with(1, {{OxmField::EthType, 0x0800}});
    PipelineConfig cfg;  // MissBehaviour::Drop is the default and 5.4's default
    REQUIRE(cfg.miss == MissBehaviour::Drop);

    const PipelineResult r = run_pipeline_on(tables, ctx, kSec, cfg, kFourPorts);
    CHECK(r.table_miss);
    CHECK(r.outcome == PipelineOutcome::Dropped);
    CHECK(r.outputs.empty());
    // The reason is still recorded, because a table-miss that DOES reach the controller must say
    // OFPR_NO_MATCH, and the only way to be sure of that is for the miss to set it either way.
    CHECK(r.reason == PacketInReason::NoMatch);
}

TEST_CASE("a table miss reaches the controller only because a switch configuration says so",
          "[openflow][pipeline][miss]") {
    auto tables = one_table();
    PipelineContext ctx = ctx_with(1, {{OxmField::EthType, 0x0800}});
    PipelineConfig cfg;
    cfg.miss = MissBehaviour::Controller;  // 5.4's "A switch configuration [...] may override"
    cfg.miss_max_len = 128;

    const PipelineResult r = run_pipeline_on(tables, ctx, kSec, cfg, kFourPorts);
    CHECK(r.table_miss);
    CHECK(r.outcome == PipelineOutcome::ToController);
    REQUIRE(r.outputs.size() == 1);
    CHECK(r.outputs[0].controller());
    CHECK(r.outputs[0].max_len == 128);
    CHECK(r.reason == PacketInReason::NoMatch);
}

TEST_CASE("a table-miss FLOW ENTRY is an ordinary entry, and its packet-in says OFPR_NO_MATCH",
          "[openflow][pipeline][miss]") {
    // 5.4: "The table-miss flow entry behave in most ways like any other flow entry"; it is
    // "identified by its match and its priority [...] it wildcards all match fields (all fields
    // omitted) and has the lowest priority (0)". And: "If the table-miss flow entry directly sends
    // packets to the controller using the CONTROLLER port, the packet-in reason must identify a
    // table-miss (see A.4.1)."
    auto tables = one_table();
    tables.at(0).add(entry(0, Match{}, {apply({output(kPortController, 0xffff)})}), 0);
    PipelineContext ctx = ctx_with(1, {{OxmField::EthType, 0x0800}});
    PipelineConfig cfg;  // the DEFAULT, drop: the entry is what sends to the controller

    const PipelineResult r = run_pipeline_on(tables, ctx, kSec, cfg, kFourPorts);
    CHECK_FALSE(r.table_miss);  // an entry matched, so it is not a miss at all
    CHECK(r.outcome == PipelineOutcome::ToController);
    CHECK(r.reason == PacketInReason::NoMatch);
    REQUIRE(r.outputs.size() == 1);
    CHECK(r.outputs[0].max_len == 0xffff);
}

TEST_CASE("an ordinary entry that outputs to the controller says OFPR_ACTION, not OFPR_NO_MATCH",
          "[openflow][pipeline][miss]") {
    // The distinction A.4.1 draws: the SAME action produces a different reason depending on
    // whether the entry that carried it was the table-miss entry. Getting this wrong makes a
    // controller's "why am I seeing this packet" unanswerable.
    auto tables = one_table();
    tables.at(0).add(entry(100, match_of({tlv(OxmField::EthType, 0x0806)}),
                           {apply({output(kPortController, 0xffff)})}),
                     0);
    PipelineContext ctx = ctx_with(1, {{OxmField::EthType, 0x0806}});
    const PipelineResult r = run_pipeline_on(tables, ctx, kSec, PipelineConfig{}, kFourPorts);
    CHECK(r.outcome == PipelineOutcome::ToController);
    CHECK(r.reason == PacketInReason::Action);
}

// =================================================================================================
// 5.9  the instruction set
// =================================================================================================

TEST_CASE("instructions execute in the specification's order, not the decoded order",
          "[openflow][pipeline][instructions]") {
    // 5.9: "The instructions of the set execute in the order specified by this above list" -
    // Clear-Actions before Write-Actions. Decoded in the opposite order, the write must still
    // survive, because clear runs first whatever order the wire put them in.
    auto tables = one_table();
    Instruction clear;
    clear.type = InstructionType::ClearActions;
    tables.at(0).add(entry(1, Match{}, {write({output(2)}), clear}), 0);
    PipelineContext ctx = ctx_with(1, {});
    const PipelineResult r = run_pipeline_on(tables, ctx, kSec, PipelineConfig{}, kFourPorts);
    CHECK(r.outcome == PipelineOutcome::Forwarded);
    REQUIRE(r.outputs.size() == 1);
    CHECK(r.outputs[0].port == 2);
}

TEST_CASE("two instructions of one type are refused: 5.9 permits a maximum of one",
          "[openflow][pipeline][instructions]") {
    auto tables = one_table();
    tables.at(0).add(entry(1, Match{}, {apply({output(2)}), apply({output(3)})}), 0);
    PipelineContext ctx = ctx_with(1, {});
    const PipelineResult r = run_pipeline_on(tables, ctx, kSec, PipelineConfig{}, kFourPorts);
    CHECK(r.outcome == PipelineOutcome::Refused);
    CHECK(r.refusal.find("maximum of one") != std::string::npos);
}

TEST_CASE("write-metadata is masked exactly as 5.9 states", "[openflow][pipeline][instructions]") {
    // "new metadata = old metadata & ~mask | value & mask"
    auto tables = one_table();
    Instruction wm;
    wm.type = InstructionType::WriteMetadata;
    wm.metadata = 0xffffffffffffffffULL;
    wm.metadata_mask = 0x00000000000000ffULL;
    tables.at(0).add(entry(1, Match{}, {wm, apply({output(2)})}), 0);
    PipelineContext ctx = ctx_with(1, {});
    const PipelineResult r = run_pipeline_on(tables, ctx, kSec, PipelineConfig{}, kFourPorts);
    CHECK(r.metadata == 0xffULL);
}

TEST_CASE("goto-table must go forward, and a backward goto is refused by name",
          "[openflow][pipeline][instructions]") {
    // 5.9: "The table-id must be greater than the current table-id." That sentence is the
    // specification's own termination guarantee: it is why run_pipeline needs no visit counter.
    std::map<std::uint8_t, FlowTable> tables;
    for (std::uint8_t i = 0; i < 3; ++i) tables.emplace(i, FlowTable{i});
    tables.at(0).add(entry(1, Match{}, {goto_table(1)}), 0);
    tables.at(1).add(entry(1, Match{}, {goto_table(0)}), 0);  // backwards

    PipelineContext ctx = ctx_with(1, {});
    const PipelineResult r = run_pipeline_on(tables, ctx, kSec, PipelineConfig{}, kFourPorts);
    CHECK(r.outcome == PipelineOutcome::Refused);
    CHECK(r.refusal.find("greater than the current table") != std::string::npos);
    CHECK(r.tables_visited == 2);
}

TEST_CASE("the action set is carried between tables", "[openflow][pipeline][instructions]") {
    // 5.10: "The action set is carried between flow tables."
    std::map<std::uint8_t, FlowTable> tables;
    for (std::uint8_t i = 0; i < 3; ++i) tables.emplace(i, FlowTable{i});
    tables.at(0).add(entry(1, Match{}, {write({output(3)}), goto_table(2)}), 0);
    tables.at(2).add(entry(1, Match{}, {}), 0);  // no instructions: the set executes here
    PipelineContext ctx = ctx_with(1, {});
    const PipelineResult r = run_pipeline_on(tables, ctx, kSec, PipelineConfig{}, kFourPorts);
    CHECK(r.outcome == PipelineOutcome::Forwarded);
    REQUIRE(r.outputs.size() == 1);
    CHECK(r.outputs[0].port == 3);
    CHECK(r.tables_visited == 2);
    CHECK(r.last_table == 2);
}

// =================================================================================================
// 5.10 / 5.11  the action set and the action list
// =================================================================================================

TEST_CASE("write-actions is a set: a second action of one type overwrites the first",
          "[openflow][pipeline][actionset]") {
    // 5.9: "If an action of the given type exists in the current set, overwrite it, otherwise add
    // it." Two outputs written to the SET leave one; two outputs in an apply LIST leave two.
    auto tables = one_table();
    tables.at(0).add(entry(1, Match{}, {write({output(2), output(3)})}), 0);
    PipelineContext ctx = ctx_with(1, {});
    const PipelineResult r = run_pipeline_on(tables, ctx, kSec, PipelineConfig{}, kFourPorts);
    REQUIRE(r.outputs.size() == 1);
    CHECK(r.outputs[0].port == 3);  // the later write won
}

TEST_CASE("apply-actions is a list: every action runs, in order",
          "[openflow][pipeline][actionset]") {
    // A.2.4: "For the Apply-Actions instruction, the actions field is treated as a list and the
    // actions are applied to the packet in-order."
    auto tables = one_table();
    tables.at(0).add(entry(1, Match{}, {apply({output(2), output(3), output(2)})}), 0);
    PipelineContext ctx = ctx_with(1, {});
    const PipelineResult r = run_pipeline_on(tables, ctx, kSec, PipelineConfig{}, kFourPorts);
    REQUIRE(r.outputs.size() == 3);
    CHECK(r.outputs[0].port == 2);
    CHECK(r.outputs[1].port == 3);
    CHECK(r.outputs[2].port == 2);
}

TEST_CASE("an empty action set drops the packet, and 5.10 says so in as many words",
          "[openflow][pipeline][actionset]") {
    // "If no output action and no group action were specified in an action set, the packet is
    // dropped." A matched entry with no instructions is therefore a drop, not a forward.
    auto tables = one_table();
    tables.at(0).add(entry(1, Match{}, {}), 0);
    PipelineContext ctx = ctx_with(1, {});
    const PipelineResult r = run_pipeline_on(tables, ctx, kSec, PipelineConfig{}, kFourPorts);
    CHECK_FALSE(r.table_miss);  // an entry matched
    CHECK(r.outcome == PipelineOutcome::Dropped);
}

TEST_CASE("set-field writes a field the packet has and refuses one it does not",
          "[openflow][pipeline][actionset]") {
    auto tables = one_table();
    Action sf;
    sf.type = ActionType::SetField;
    sf.field = tlv(OxmField::EthDst, 0x001122334455ULL);
    tables.at(0).add(entry(1, Match{}, {apply({sf, output(2)})}), 0);

    PipelineContext with = ctx_with(1, {{OxmField::EthDst, 0xaabbccddeeffULL}});
    const PipelineResult r1 = run_pipeline_on(tables, with, kSec, PipelineConfig{}, kFourPorts);
    CHECK(r1.outcome == PipelineOutcome::Forwarded);
    CHECK(with.fields.at(OxmField::EthDst) == be(0x001122334455ULL, 6));

    PipelineContext without = ctx_with(1, {});  // no eth_dst at all
    const PipelineResult r2 = run_pipeline_on(tables, without, kSec, PipelineConfig{}, kFourPorts);
    CHECK(r2.outcome == PipelineOutcome::Refused);
    CHECK(r2.refusal.find("carries no such field") != std::string::npos);
}

TEST_CASE("the action-set order is the eleven steps of 5.10, as a total order",
          "[openflow][pipeline][actionset]") {
    // Every type in the table has a distinct rank, the ranks respect the step boundaries the
    // specification states, and the two types the specification resolves AFTER the set (group and
    // output) are deliberately outside it.
    std::vector<std::size_t> ranks;
    for (const ActionType t : kActionSetOrder) ranks.push_back(action_set_rank(t));
    for (std::size_t i = 1; i < ranks.size(); ++i) CHECK(ranks[i] == ranks[i - 1] + 1);
    // Step boundaries, in the specification's words.
    CHECK(action_set_rank(ActionType::CopyTtlIn) < action_set_rank(ActionType::PopVlan));   // 1 < 2
    CHECK(action_set_rank(ActionType::PopVlan) < action_set_rank(ActionType::PushMpls));    // 2 < 3
    CHECK(action_set_rank(ActionType::PushMpls) < action_set_rank(ActionType::PushPbb));    // 3 < 4
    CHECK(action_set_rank(ActionType::PushPbb) < action_set_rank(ActionType::PushVlan));    // 4 < 5
    CHECK(action_set_rank(ActionType::PushVlan) < action_set_rank(ActionType::CopyTtlOut)); // 5 < 6
    CHECK(action_set_rank(ActionType::CopyTtlOut) < action_set_rank(ActionType::DecNwTtl)); // 6 < 7
    CHECK(action_set_rank(ActionType::DecNwTtl) < action_set_rank(ActionType::SetField));   // 7 < 8
    CHECK(action_set_rank(ActionType::SetField) < action_set_rank(ActionType::SetQueue));   // 8 < 9
    // 10 and 11 are not in the table: they are resolved after it.
    CHECK(action_set_rank(ActionType::Group) == kActionSetOrder.size());
    CHECK(action_set_rank(ActionType::Output) == kActionSetOrder.size());
}

// =================================================================================================
// 4.5  the reserved ports
// =================================================================================================

TEST_CASE("OFPP_FLOOD excludes blocked ports and OFPP_ALL does not: that is the whole difference",
          "[openflow][pipeline][ports]") {
    // 4.5: OFPP_FLOOD is "All physical ports in VLAN, except input port and those blocked or link
    // down"; OFPP_ALL is "All physical ports except input port". Collapsing the two would lose the
    // only thing that distinguishes them.
    const std::map<std::uint32_t, bool> ports{{1, false}, {2, true}, {3, false}, {4, false}};
    CHECK(resolve_output(kPortFlood, 1, ports) == std::vector<std::uint32_t>{3, 4});
    CHECK(resolve_output(kPortAll, 1, ports) == std::vector<std::uint32_t>{2, 3, 4});
}

TEST_CASE("OFPP_IN_PORT must be named explicitly to send back out the ingress",
          "[openflow][pipeline][ports]") {
    // 4.5: "This reserved port must be explicitly used in order to send back out of the input
    // port." So neither FLOOD nor ALL includes it, and IN_PORT is exactly it.
    CHECK(resolve_output(kPortInPort, 2, kFourPorts) == std::vector<std::uint32_t>{2});
    const auto flood = resolve_output(kPortFlood, 2, kFourPorts);
    CHECK(std::find(flood.begin(), flood.end(), 2u) == flood.end());
    const auto all = resolve_output(kPortAll, 2, kFourPorts);
    CHECK(std::find(all.begin(), all.end(), 2u) == all.end());
}

TEST_CASE("the reserved ports a flow action may not use are refused by name",
          "[openflow][pipeline][ports]") {
    struct Case {
        std::uint32_t port;
        const char* expect;
    };
    const std::vector<Case> cases{
        {kPortTable, "packet-out"},     // 4.5: "can only be used in packet-out messages"
        {kPortNormal, "hybrid switch"}, // 5.1: we are an OpenFlow-only switch
        {kPortLocal, "no local port"},
        {kPortAny, "wildcard"},
    };
    for (const Case& c : cases) {
        auto tables = one_table();
        tables.at(0).add(entry(1, Match{}, {apply({output(c.port)})}), 0);
        PipelineContext ctx = ctx_with(1, {});
        const PipelineResult r = run_pipeline_on(tables, ctx, kSec, PipelineConfig{}, kFourPorts);
        INFO("port 0x" << std::hex << c.port << " gave: " << r.refusal);
        CHECK(r.outcome == PipelineOutcome::Refused);
        CHECK(r.refusal.find(c.expect) != std::string::npos);
    }
}

TEST_CASE("output to a port that does not exist forwards nowhere and is not an error",
          "[openflow][pipeline][ports]") {
    // A controller may have been told about a port that has since gone. Dropping is what a real
    // switch does; refusing would make a stale controller view look like a malformed flow.
    auto tables = one_table();
    tables.at(0).add(entry(1, Match{}, {apply({output(99)})}), 0);
    PipelineContext ctx = ctx_with(1, {});
    const PipelineResult r = run_pipeline_on(tables, ctx, kSec, PipelineConfig{}, kFourPorts);
    CHECK(r.outcome == PipelineOutcome::Dropped);
    CHECK(r.refusal.empty());
}

// =================================================================================================
// what is refused rather than approximated
// =================================================================================================

TEST_CASE("every action this switch cannot carry out is refused, and says which it was",
          "[openflow][pipeline][refusal]") {
    // The failure mode this prevents: forwarding a packet whose headers were supposed to change
    // and did not. A switch that silently ignores a push_vlan delivers an untagged frame where the
    // controller asked for a tagged one, and nothing downstream can tell.
    const std::vector<ActionType> unimplemented{
        ActionType::PushVlan,  ActionType::PopVlan,    ActionType::PushMpls, ActionType::PopMpls,
        ActionType::PushPbb,   ActionType::PopPbb,     ActionType::SetMplsTtl,
        ActionType::DecMplsTtl, ActionType::CopyTtlOut, ActionType::CopyTtlIn,
        ActionType::SetNwTtl,  ActionType::DecNwTtl,   ActionType::Group,
        ActionType::Experimenter};
    for (const ActionType t : unimplemented) {
        auto tables = one_table();
        Action a;
        a.type = t;
        tables.at(0).add(entry(1, Match{}, {apply({a, output(2)})}), 0);
        PipelineContext ctx = ctx_with(1, {});
        const PipelineResult r = run_pipeline_on(tables, ctx, kSec, PipelineConfig{}, kFourPorts);
        INFO(to_string(t) << " gave: " << r.refusal);
        CHECK(r.outcome == PipelineOutcome::Refused);
        CHECK_FALSE(r.refusal.empty());
        CHECK(r.outputs.empty());  // nothing is forwarded on a refusal
    }
}

TEST_CASE("a group action in the action set overrides output, so ignoring it is refused",
          "[openflow][pipeline][refusal]") {
    // 5.10: "If both an output action and a group action are specified in an action set, the
    // output action is ignored and the group action takes precedence." So a switch with no group
    // table MUST refuse rather than fall back to the output: falling back forwards the packet
    // exactly where the controller said not to.
    auto tables = one_table();
    Action g;
    g.type = ActionType::Group;
    g.group_id = 7;
    tables.at(0).add(entry(1, Match{}, {write({output(2), g})}), 0);
    PipelineContext ctx = ctx_with(1, {});
    const PipelineResult r = run_pipeline_on(tables, ctx, kSec, PipelineConfig{}, kFourPorts);
    CHECK(r.outcome == PipelineOutcome::Refused);
    CHECK(r.refusal.find("override output") != std::string::npos);
    CHECK(r.outputs.empty());
}

TEST_CASE("a meter instruction is refused, because a meter may drop the packet",
          "[openflow][pipeline][refusal]") {
    auto tables = one_table();
    Instruction mt;
    mt.type = InstructionType::Meter;
    mt.meter_id = 3;
    tables.at(0).add(entry(1, Match{}, {mt, apply({output(2)})}), 0);
    PipelineContext ctx = ctx_with(1, {});
    const PipelineResult r = run_pipeline_on(tables, ctx, kSec, PipelineConfig{}, kFourPorts);
    CHECK(r.outcome == PipelineOutcome::Refused);
    CHECK(r.refusal.find("OFPIT_METER") != std::string::npos);
}

TEST_CASE("a goto to a table this switch does not have is refused, not silently ended",
          "[openflow][pipeline][refusal]") {
    auto tables = one_table();  // table 0 only
    tables.at(0).add(entry(1, Match{}, {goto_table(5)}), 0);
    PipelineContext ctx = ctx_with(1, {});
    const PipelineResult r = run_pipeline_on(tables, ctx, kSec, PipelineConfig{}, kFourPorts);
    CHECK(r.outcome == PipelineOutcome::Refused);
    CHECK(r.refusal.find("no such table") != std::string::npos);
}

// =================================================================================================
// 5.3  the ambiguity the specification leaves undefined
// =================================================================================================

TEST_CASE("the pipeline reports an ambiguous lookup rather than hiding it",
          "[openflow][pipeline]") {
    // 5.3: "If there are multiple matching flow entries with the same highest priority, the
    // selected flow entry is explicitly undefined." The table says so; the pipeline must carry it
    // up, because a result that cannot be reproduced across implementations has to be visible.
    auto tables = one_table();
    tables.at(0).add(entry(10, match_of({tlv(OxmField::EthType, 0x0800)}), {apply({output(2)})}), 0);
    tables.at(0).add(entry(10, match_of({tlv(OxmField::InPort, 1)}), {apply({output(3)})}), 0);
    PipelineContext ctx = ctx_with(1, {{OxmField::EthType, 0x0800}});
    const PipelineResult r = run_pipeline_on(tables, ctx, kSec, PipelineConfig{}, kFourPorts);
    CHECK(r.ambiguous);
}

TEST_CASE("a table miss discards the action set it inherited, rather than forwarding on it",
          "[openflow][pipeline][miss]") {
    // 5.1 draws the distinction in two sentences. An ENTRY that stops the pipeline executes the
    // action set - "When pipeline processing stops, the packet is processed with its associated
    // action set and usually forwarded". A MISS does not: 5.4's "packets unmatched by flow entries
    // are dropped (discarded)".
    //
    // Table 0 writes output:2 into the set and goes to table 1, which matches nothing. Executing
    // the inherited set there would forward out port 2 a packet the specification says to discard,
    // which is what this pipeline did until 2026-12-21.
    std::map<std::uint8_t, FlowTable> tables;
    for (std::uint8_t i = 0; i < 2; ++i) tables.emplace(i, FlowTable{i});
    tables.at(0).add(entry(1, Match{}, {write({output(2)}), goto_table(1)}), 0);
    // table 1: empty

    PipelineContext ctx = ctx_with(1, {});
    const PipelineResult r = run_pipeline_on(tables, ctx, kSec, PipelineConfig{}, kFourPorts);
    CHECK(r.table_miss);
    CHECK(r.last_table == 1);
    CHECK(r.outcome == PipelineOutcome::Dropped);
    CHECK(r.outputs.empty());

    // And with the miss configured to reach the controller, the controller is the ONLY output:
    // the inherited port-2 output is still discarded.
    PipelineConfig to_ctl;
    to_ctl.miss = MissBehaviour::Controller;
    PipelineContext ctx2 = ctx_with(1, {});
    const PipelineResult r2 = run_pipeline_on(tables, ctx2, kSec, to_ctl, kFourPorts);
    REQUIRE(r2.outputs.size() == 1);
    CHECK(r2.outputs[0].controller());
    CHECK(r2.outcome == PipelineOutcome::ToController);
}

TEST_CASE("an entry with no goto DOES execute the action set it inherited",
          "[openflow][pipeline][miss]") {
    // The other half of the same sentence, so that the test above cannot pass by a pipeline that
    // simply never executes an inherited set.
    std::map<std::uint8_t, FlowTable> tables;
    for (std::uint8_t i = 0; i < 2; ++i) tables.emplace(i, FlowTable{i});
    tables.at(0).add(entry(1, Match{}, {write({output(2)}), goto_table(1)}), 0);
    tables.at(1).add(entry(1, Match{}, {}), 0);  // matches, and does not goto

    PipelineContext ctx = ctx_with(1, {});
    const PipelineResult r = run_pipeline_on(tables, ctx, kSec, PipelineConfig{}, kFourPorts);
    CHECK_FALSE(r.table_miss);
    CHECK(r.outcome == PipelineOutcome::Forwarded);
    REQUIRE(r.outputs.size() == 1);
    CHECK(r.outputs[0].port == 2);
}

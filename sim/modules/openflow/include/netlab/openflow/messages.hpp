// Decoded OpenFlow 1.3 messages: what a decode produces, and what a flow table and a controller
// read. Structures, not bytes - the wire layout lives in src/decode.cpp.
#ifndef NETLAB_OPENFLOW_MESSAGES_HPP
#define NETLAB_OPENFLOW_MESSAGES_HPP

#include <array>
#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <variant>
#include <vector>

#include "netlab/openflow/wire.hpp"

namespace netlab::openflow {

// ---- OXM match (A.2.3.3) --------------------------------------------------------------------

// oxm_class. Only OFPXMC_OPENFLOW_BASIC carries the standard fields; the others are passed
// through as opaque so an experimenter field does not make the whole match undecodable.
enum class OxmClass : std::uint16_t {
    Nxm0 = 0x0000,
    Nxm1 = 0x0001,
    OpenFlowBasic = 0x8000,
    Experimenter = 0xffff,
};

// oxm_ofb_match_fields (A.2.3.7), all 40 of them, in the specification's order so the enumerator
// value IS the oxm_field number.
enum class OxmField : std::uint8_t {
    InPort = 0,
    InPhyPort = 1,
    Metadata = 2,
    EthDst = 3,
    EthSrc = 4,
    EthType = 5,
    VlanVid = 6,
    VlanPcp = 7,
    IpDscp = 8,
    IpEcn = 9,
    IpProto = 10,
    Ipv4Src = 11,
    Ipv4Dst = 12,
    TcpSrc = 13,
    TcpDst = 14,
    UdpSrc = 15,
    UdpDst = 16,
    SctpSrc = 17,
    SctpDst = 18,
    Icmpv4Type = 19,
    Icmpv4Code = 20,
    ArpOp = 21,
    ArpSpa = 22,
    ArpTpa = 23,
    ArpSha = 24,
    ArpTha = 25,
    Ipv6Src = 26,
    Ipv6Dst = 27,
    Ipv6Flabel = 28,
    Icmpv6Type = 29,
    Icmpv6Code = 30,
    Ipv6NdTarget = 31,
    Ipv6NdSll = 32,
    Ipv6NdTll = 33,
    MplsLabel = 34,
    MplsTc = 35,
    MplsBos = 36,
    PbbIsid = 37,
    TunnelId = 38,
    Ipv6Exthdr = 39,
};

// The name Ryu and ovs-ofctl both use for a field, which is what makes the two corpora
// comparable: "in_port", "eth_dst", "vlan_vid". Empty for a field number the specification does
// not define.
std::string_view oxm_field_name(OxmField f);
// Payload width in bytes, without the mask. 0 when the field number is not a standard one.
std::size_t oxm_field_width(OxmField f);
bool oxm_field_is_maskable(OxmField f);

// One TLV. `value` and `mask` hold the payload in wire order, so a 6-byte MAC and a 16-byte IPv6
// address need no separate types; `mask` is empty when the has-mask bit is clear.
struct OxmTlv {
    OxmClass oxm_class = OxmClass::OpenFlowBasic;
    std::uint8_t field = 0;      // oxm_field, valid as OxmField when oxm_class is OpenFlowBasic
    bool has_mask = false;
    std::uint32_t experimenter = 0;  // only when oxm_class == Experimenter
    std::vector<std::byte> value;
    std::vector<std::byte> mask;

    bool basic() const { return oxm_class == OxmClass::OpenFlowBasic; }
    std::string_view name() const;
    // Value equality, so two matches can be compared as a whole: a flow mod that names the same
    // fields with the same values and masks is the same entry however its bytes were ordered.
    friend bool operator==(const OxmTlv& a, const OxmTlv& b) {
        return a.oxm_class == b.oxm_class && a.field == b.field && a.has_mask == b.has_mask &&
               a.experimenter == b.experimenter && a.value == b.value && a.mask == b.mask;
    }
    // The payload as an unsigned integer, for the fields up to 8 bytes wide. Wider fields (the
    // addresses) are compared as bytes.
    std::uint64_t as_u64() const;
    std::uint64_t mask_as_u64() const;
};

// ofp_match, type OFPMT_OXM. Held in oxm_field order rather than wire order, because two matches
// that differ only in the order their TLVs were written are the same match, and an ordered
// container is what the determinism contract requires (never a hash).
struct Match {
    std::uint16_t type = 1;  // OFPMT_OXM
    std::uint16_t length = 4;  // ofp_match.length as the bytes carried it, padding excluded
    std::map<std::uint32_t, OxmTlv> fields;  // key: (class << 16) | (field << 1) | has_mask

    bool empty() const { return fields.empty(); }
    const OxmTlv* find(OxmField f) const;
    // The TLVs in wire order as they were read, for a round-trip that must preserve order.
    std::vector<OxmTlv> in_wire_order() const;
    std::vector<std::uint32_t> wire_order;  // keys, in the order the bytes carried them
};

// ---- actions (A.2.5) ------------------------------------------------------------------------

enum class ActionType : std::uint16_t {
    Output = 0,
    CopyTtlOut = 11,
    CopyTtlIn = 12,
    SetMplsTtl = 15,
    DecMplsTtl = 16,
    PushVlan = 17,
    PopVlan = 18,
    PushMpls = 19,
    PopMpls = 20,
    SetQueue = 21,
    Group = 22,
    SetNwTtl = 23,
    DecNwTtl = 24,
    SetField = 25,
    PushPbb = 26,
    PopPbb = 27,
    Experimenter = 0xffff,
};
std::string_view to_string(ActionType t);

struct Action {
    ActionType type = ActionType::Output;
    std::uint16_t len = 0;
    // OFPAT_OUTPUT
    std::uint32_t port = 0;
    std::uint16_t max_len = 0;
    // OFPAT_SET_MPLS_TTL / SET_NW_TTL
    std::uint8_t ttl = 0;
    // OFPAT_PUSH_VLAN / PUSH_MPLS / POP_MPLS / PUSH_PBB
    std::uint16_t ethertype = 0;
    // OFPAT_SET_QUEUE
    std::uint32_t queue_id = 0;
    // OFPAT_GROUP
    std::uint32_t group_id = 0;
    // OFPAT_SET_FIELD
    std::optional<OxmTlv> field;
    // OFPAT_EXPERIMENTER
    std::uint32_t experimenter = 0;
    std::vector<std::byte> body;
};

// ---- instructions (A.2.4) --------------------------------------------------------------------

enum class InstructionType : std::uint16_t {
    GotoTable = 1,
    WriteMetadata = 2,
    WriteActions = 3,
    ApplyActions = 4,
    ClearActions = 5,
    Meter = 6,
    Experimenter = 0xffff,
};
std::string_view to_string(InstructionType t);

struct Instruction {
    InstructionType type = InstructionType::ApplyActions;
    std::uint16_t len = 0;
    std::uint8_t table_id = 0;                 // GOTO_TABLE
    std::uint64_t metadata = 0;                // WRITE_METADATA
    std::uint64_t metadata_mask = 0;           // WRITE_METADATA
    std::uint32_t meter_id = 0;                // METER
    std::vector<Action> actions;               // WRITE/APPLY/CLEAR_ACTIONS
    std::uint32_t experimenter = 0;            // EXPERIMENTER
    std::vector<std::byte> body;               // EXPERIMENTER
};

// ---- message bodies ---------------------------------------------------------------------------

enum class FlowModCommand : std::uint8_t {
    Add = 0,
    Modify = 1,
    ModifyStrict = 2,
    Delete = 3,
    DeleteStrict = 4,
};
std::string_view to_string(FlowModCommand c);

// ofp_flow_mod_flags (A.3.4.1).
inline constexpr std::uint16_t kFlowModSendFlowRem = 1 << 0;
inline constexpr std::uint16_t kFlowModCheckOverlap = 1 << 1;
inline constexpr std::uint16_t kFlowModResetCounts = 1 << 2;
inline constexpr std::uint16_t kFlowModNoPktCounts = 1 << 3;
inline constexpr std::uint16_t kFlowModNoBytCounts = 1 << 4;

struct FlowMod {
    std::uint64_t cookie = 0;
    std::uint64_t cookie_mask = 0;
    std::uint8_t table_id = 0;
    FlowModCommand command = FlowModCommand::Add;
    std::uint16_t idle_timeout = 0;
    std::uint16_t hard_timeout = 0;
    std::uint16_t priority = 0;
    std::uint32_t buffer_id = kBufferNone;
    std::uint32_t out_port = kPortAny;
    std::uint32_t out_group = kGroupAny;
    std::uint16_t flags = 0;
    Match match;
    std::vector<Instruction> instructions;
};

struct PacketIn {
    std::uint32_t buffer_id = kBufferNone;
    std::uint16_t total_len = 0;
    std::uint8_t reason = 0;
    std::uint8_t table_id = 0;
    std::uint64_t cookie = 0;
    Match match;
    std::vector<std::byte> data;
};

struct PacketOut {
    std::uint32_t buffer_id = kBufferNone;
    std::uint32_t in_port = kPortAny;
    std::uint16_t actions_len = 0;
    std::vector<Action> actions;
    std::vector<std::byte> data;
};

struct FlowRemoved {
    std::uint64_t cookie = 0;
    std::uint16_t priority = 0;
    std::uint8_t reason = 0;
    std::uint8_t table_id = 0;
    std::uint32_t duration_sec = 0;
    std::uint32_t duration_nsec = 0;
    std::uint16_t idle_timeout = 0;
    std::uint16_t hard_timeout = 0;
    std::uint64_t packet_count = 0;
    std::uint64_t byte_count = 0;
    Match match;
};

struct ErrorMsg {
    std::uint16_t type = 0;
    std::uint16_t code = 0;
    std::uint32_t experimenter = 0;  // only when type == OFPET_EXPERIMENTER
    std::vector<std::byte> data;
};

struct SwitchFeatures {
    std::uint64_t datapath_id = 0;
    std::uint32_t n_buffers = 0;
    std::uint8_t n_tables = 0;
    std::uint8_t auxiliary_id = 0;
    std::uint32_t capabilities = 0;
};

struct SwitchConfig {
    std::uint16_t flags = 0;
    std::uint16_t miss_send_len = 0;
};

struct PortMod {
    std::uint32_t port_no = 0;
    std::array<std::byte, 6> hw_addr{};
    std::uint32_t config = 0;
    std::uint32_t mask = 0;
    std::uint32_t advertise = 0;
};

// ofp_port (A.2.1): 64 bytes, and the one place in the protocol where a fixed-width name field
// appears. `name` is kept as the bytes carried, NUL padding included, because trimming it here
// would make two differently-padded wire forms decode the same.
struct Port {
    std::uint32_t port_no = 0;
    std::array<std::byte, 6> hw_addr{};
    std::array<char, 16> name{};
    std::uint32_t config = 0;
    std::uint32_t state = 0;
    std::uint32_t curr = 0;
    std::uint32_t advertised = 0;
    std::uint32_t supported = 0;
    std::uint32_t peer = 0;
    std::uint32_t curr_speed = 0;
    std::uint32_t max_speed = 0;

    // The name up to its first NUL.
    std::string name_str() const {
        std::size_t n = 0;
        while (n < name.size() && name[n] != '\0') ++n;
        return std::string(name.data(), n);
    }
};

struct PortStatus {
    std::uint8_t reason = 0;
    Port desc;
};

struct TableMod {
    std::uint8_t table_id = 0;
    std::uint32_t config = 0;
};

struct RoleMsg {
    std::uint32_t role = 0;
    std::uint64_t generation_id = 0;
};

struct AsyncConfig {
    std::array<std::uint32_t, 2> packet_in_mask{};
    std::array<std::uint32_t, 2> port_status_mask{};
    std::array<std::uint32_t, 2> flow_removed_mask{};
};

enum class MeterBandType : std::uint16_t { Drop = 1, DscpRemark = 2, Experimenter = 0xffff };

struct MeterBand {
    MeterBandType type = MeterBandType::Drop;
    std::uint16_t len = 0;
    std::uint32_t rate = 0;
    std::uint32_t burst_size = 0;
    std::uint8_t prec_level = 0;      // DSCP_REMARK
    std::uint32_t experimenter = 0;   // EXPERIMENTER
};

struct MeterMod {
    std::uint16_t command = 0;
    std::uint16_t flags = 0;
    std::uint32_t meter_id = 0;
    std::vector<MeterBand> bands;
};

struct GroupBucket {
    std::uint16_t len = 0;
    std::uint16_t weight = 0;
    std::uint32_t watch_port = 0;
    std::uint32_t watch_group = 0;
    std::vector<Action> actions;
};

struct GroupMod {
    std::uint16_t command = 0;
    std::uint8_t type = 0;
    std::uint32_t group_id = 0;
    std::vector<GroupBucket> buckets;
};

struct Multipart {
    std::uint16_t mp_type = 0;
    std::uint16_t flags = 0;
    std::vector<std::byte> body;  // the body is kept raw: its shape depends on mp_type
};

struct Experimenter {
    std::uint32_t experimenter = 0;
    std::uint32_t exp_type = 0;
    std::vector<std::byte> body;
};

// A body this decoder keeps as bytes: either there is nothing in it (ECHO, BARRIER,
// FEATURES_REQUEST, GET_CONFIG_REQUEST, GET_ASYNC_REQUEST) or its contents are a list this round
// does not take apart - HELLO's version bitmap elements and QUEUE_GET_CONFIG_REPLY's queue
// properties. Both are framed and length-checked; neither is interpreted. Said plainly rather
// than left to be discovered: a caller that needs those lists has to decode them itself for now.
struct Opaque {
    std::vector<std::byte> body;
};

using Body = std::variant<Opaque, ErrorMsg, SwitchFeatures, SwitchConfig, PacketIn, FlowRemoved,
                          PacketOut, FlowMod, GroupMod, PortMod, PortStatus, TableMod, Multipart,
                          RoleMsg, AsyncConfig, MeterMod, Experimenter>;

struct Message {
    Header header;
    MsgType type = MsgType::Hello;
    Body body;

    template <typename T>
    const T* get() const {
        return std::get_if<T>(&body);
    }
};

}  // namespace netlab::openflow

#endif

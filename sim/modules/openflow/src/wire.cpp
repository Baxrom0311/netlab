#include "netlab/openflow/wire.hpp"

#include <array>
#include <utility>

namespace netlab::openflow {
namespace {

constexpr std::array<std::pair<MsgType, std::string_view>, 30> kTypeNames{{
    {MsgType::Hello, "OFPT_HELLO"},
    {MsgType::Error, "OFPT_ERROR"},
    {MsgType::EchoRequest, "OFPT_ECHO_REQUEST"},
    {MsgType::EchoReply, "OFPT_ECHO_REPLY"},
    {MsgType::Experimenter, "OFPT_EXPERIMENTER"},
    {MsgType::FeaturesRequest, "OFPT_FEATURES_REQUEST"},
    {MsgType::FeaturesReply, "OFPT_FEATURES_REPLY"},
    {MsgType::GetConfigRequest, "OFPT_GET_CONFIG_REQUEST"},
    {MsgType::GetConfigReply, "OFPT_GET_CONFIG_REPLY"},
    {MsgType::SetConfig, "OFPT_SET_CONFIG"},
    {MsgType::PacketIn, "OFPT_PACKET_IN"},
    {MsgType::FlowRemoved, "OFPT_FLOW_REMOVED"},
    {MsgType::PortStatus, "OFPT_PORT_STATUS"},
    {MsgType::PacketOut, "OFPT_PACKET_OUT"},
    {MsgType::FlowMod, "OFPT_FLOW_MOD"},
    {MsgType::GroupMod, "OFPT_GROUP_MOD"},
    {MsgType::PortMod, "OFPT_PORT_MOD"},
    {MsgType::TableMod, "OFPT_TABLE_MOD"},
    {MsgType::MultipartRequest, "OFPT_MULTIPART_REQUEST"},
    {MsgType::MultipartReply, "OFPT_MULTIPART_REPLY"},
    {MsgType::BarrierRequest, "OFPT_BARRIER_REQUEST"},
    {MsgType::BarrierReply, "OFPT_BARRIER_REPLY"},
    {MsgType::QueueGetConfigRequest, "OFPT_QUEUE_GET_CONFIG_REQUEST"},
    {MsgType::QueueGetConfigReply, "OFPT_QUEUE_GET_CONFIG_REPLY"},
    {MsgType::RoleRequest, "OFPT_ROLE_REQUEST"},
    {MsgType::RoleReply, "OFPT_ROLE_REPLY"},
    {MsgType::GetAsyncRequest, "OFPT_GET_ASYNC_REQUEST"},
    {MsgType::GetAsyncReply, "OFPT_GET_ASYNC_REPLY"},
    {MsgType::SetAsync, "OFPT_SET_ASYNC"},
    {MsgType::MeterMod, "OFPT_METER_MOD"},
}};

constexpr std::array<std::string_view, 14> kBadRequest{
    "OFPBRC_BAD_VERSION", "OFPBRC_BAD_TYPE",    "OFPBRC_BAD_MULTIPART",
    "OFPBRC_BAD_EXPERIMENTER", "OFPBRC_BAD_EXP_TYPE", "OFPBRC_EPERM",
    "OFPBRC_BAD_LEN", "OFPBRC_BUFFER_EMPTY", "OFPBRC_BUFFER_UNKNOWN",
    "OFPBRC_BAD_TABLE_ID", "OFPBRC_IS_SLAVE", "OFPBRC_BAD_PORT",
    "OFPBRC_BAD_PACKET", "OFPBRC_MULTIPART_BUFFER_OVERFLOW"};

constexpr std::array<std::string_view, 12> kMeterMod{
    "OFPMMFC_UNKNOWN", "OFPMMFC_METER_EXISTS", "OFPMMFC_INVALID_METER", "OFPMMFC_UNKNOWN_METER",
    "OFPMMFC_BAD_COMMAND", "OFPMMFC_BAD_FLAGS", "OFPMMFC_BAD_RATE", "OFPMMFC_BAD_BURST",
    "OFPMMFC_BAD_BAND", "OFPMMFC_BAD_BAND_VALUE", "OFPMMFC_OUT_OF_METERS", "OFPMMFC_OUT_OF_BANDS"};

constexpr std::array<std::string_view, 12> kBadMatch{
    "OFPBMC_BAD_TYPE", "OFPBMC_BAD_LEN", "OFPBMC_BAD_TAG", "OFPBMC_BAD_DL_ADDR_MASK",
    "OFPBMC_BAD_NW_ADDR_MASK", "OFPBMC_BAD_WILDCARDS", "OFPBMC_BAD_FIELD", "OFPBMC_BAD_VALUE",
    "OFPBMC_BAD_MASK", "OFPBMC_BAD_PREREQ", "OFPBMC_DUP_FIELD", "OFPBMC_EPERM"};

constexpr std::array<std::string_view, 16> kBadAction{
    "OFPBAC_BAD_TYPE", "OFPBAC_BAD_LEN", "OFPBAC_BAD_EXPERIMENTER", "OFPBAC_BAD_EXP_TYPE",
    "OFPBAC_BAD_OUT_PORT", "OFPBAC_BAD_ARGUMENT", "OFPBAC_EPERM", "OFPBAC_TOO_MANY",
    "OFPBAC_BAD_QUEUE", "OFPBAC_BAD_OUT_GROUP", "OFPBAC_MATCH_INCONSISTENT",
    "OFPBAC_UNSUPPORTED_ORDER", "OFPBAC_BAD_TAG", "OFPBAC_BAD_SET_TYPE", "OFPBAC_BAD_SET_LEN",
    "OFPBAC_BAD_SET_ARGUMENT"};

constexpr std::array<std::string_view, 9> kBadInstruction{
    "OFPBIC_UNKNOWN_INST", "OFPBIC_UNSUP_INST", "OFPBIC_BAD_TABLE_ID", "OFPBIC_UNSUP_METADATA",
    "OFPBIC_UNSUP_METADATA_MASK", "OFPBIC_BAD_EXPERIMENTER", "OFPBIC_BAD_EXP_TYPE",
    "OFPBIC_BAD_LEN", "OFPBIC_EPERM"};

// A.4.4 ofp_flow_mod_failed_code. The datapath's verdicts on a flow-mod, which the decoder never
// needed: a flow-mod that decodes is one the flow TABLE then judges.
constexpr std::array<std::string_view, 8> kFlowMod{
    "OFPFMFC_UNKNOWN", "OFPFMFC_TABLE_FULL", "OFPFMFC_BAD_TABLE_ID", "OFPFMFC_OVERLAP",
    "OFPFMFC_EPERM", "OFPFMFC_BAD_TIMEOUT", "OFPFMFC_BAD_COMMAND", "OFPFMFC_BAD_FLAGS"};

template <std::size_t N>
std::string_view pick(const std::array<std::string_view, N>& a, std::uint16_t code) {
    return code < N ? a[code] : std::string_view("<unknown code>");
}

}  // namespace

std::string_view to_string(MsgType t) {
    for (const auto& [k, v] : kTypeNames)
        if (k == t) return v;
    return "<unknown>";
}

bool is_known_type(std::uint8_t t) { return t <= static_cast<std::uint8_t>(MsgType::MeterMod); }

std::string_view err_type_name(ErrType t) {
    switch (t) {
        case ErrType::HelloFailed: return "OFPET_HELLO_FAILED";
        case ErrType::BadRequest: return "OFPET_BAD_REQUEST";
        case ErrType::BadAction: return "OFPET_BAD_ACTION";
        case ErrType::BadInstruction: return "OFPET_BAD_INSTRUCTION";
        case ErrType::BadMatch: return "OFPET_BAD_MATCH";
        case ErrType::FlowModFailed: return "OFPET_FLOW_MOD_FAILED";
        case ErrType::GroupModFailed: return "OFPET_GROUP_MOD_FAILED";
        case ErrType::PortModFailed: return "OFPET_PORT_MOD_FAILED";
        case ErrType::TableModFailed: return "OFPET_TABLE_MOD_FAILED";
        case ErrType::QueueOpFailed: return "OFPET_QUEUE_OP_FAILED";
        case ErrType::SwitchConfigFailed: return "OFPET_SWITCH_CONFIG_FAILED";
        case ErrType::RoleRequestFailed: return "OFPET_ROLE_REQUEST_FAILED";
        case ErrType::MeterModFailed: return "OFPET_METER_MOD_FAILED";
        case ErrType::TableFeaturesFailed: return "OFPET_TABLE_FEATURES_FAILED";
        case ErrType::Experimenter: return "OFPET_EXPERIMENTER";
    }
    return "<unknown type>";
}

std::string err_symbol(ErrType t, std::uint16_t code) {
    switch (t) {
        case ErrType::BadRequest: return std::string(pick(kBadRequest, code));
        case ErrType::MeterModFailed: return std::string(pick(kMeterMod, code));
        case ErrType::BadMatch: return std::string(pick(kBadMatch, code));
        case ErrType::BadAction: return std::string(pick(kBadAction, code));
        case ErrType::BadInstruction: return std::string(pick(kBadInstruction, code));
        case ErrType::FlowModFailed: return std::string(pick(kFlowMod, code));
        default: break;
    }
    return std::string(err_type_name(t)) + "/" + std::to_string(code);
}

std::string DecodeError::str() const { return err_symbol(type, code) + " at " + where; }

DecodeError bad_len(std::string where) {
    return DecodeError{ErrType::BadRequest, static_cast<std::uint16_t>(BadRequestCode::BadLen), std::move(where)};
}

DecodeError bad_request(BadRequestCode c, std::string where) {
    return DecodeError{ErrType::BadRequest, static_cast<std::uint16_t>(c), std::move(where)};
}

// ---- Reader ---------------------------------------------------------------------------------

void Reader::fail(DecodeError e) {
    if (!err_) err_ = std::move(e);  // the first failure is the informative one
}

bool Reader::want(std::size_t n, std::string_view field) {
    if (err_) return false;
    if (remaining() < n) {
        fail(bad_len(std::string(field) + " (want " + std::to_string(n) + " at offset " +
                     std::to_string(pos_) + ", have " + std::to_string(remaining()) + ")"));
        return false;
    }
    return true;
}

std::uint8_t Reader::u8(std::string_view field) {
    if (!want(1, field)) return 0;
    return std::to_integer<std::uint8_t>(b_[pos_++]);
}

std::uint16_t Reader::u16(std::string_view field) {
    if (!want(2, field)) return 0;
    const auto hi = static_cast<std::uint16_t>(std::to_integer<std::uint8_t>(b_[pos_]) << 8);
    const auto lo = static_cast<std::uint16_t>(std::to_integer<std::uint8_t>(b_[pos_ + 1]));
    pos_ += 2;
    return static_cast<std::uint16_t>(hi | lo);
}

std::uint32_t Reader::u32(std::string_view field) {
    if (!want(4, field)) return 0;
    std::uint32_t v = 0;
    for (std::size_t i = 0; i < 4; ++i) v = (v << 8) | std::to_integer<std::uint8_t>(b_[pos_ + i]);
    pos_ += 4;
    return v;
}

std::uint64_t Reader::u64(std::string_view field) {
    if (!want(8, field)) return 0;
    std::uint64_t v = 0;
    for (std::size_t i = 0; i < 8; ++i) v = (v << 8) | std::to_integer<std::uint8_t>(b_[pos_ + i]);
    pos_ += 8;
    return v;
}

std::span<const std::byte> Reader::take(std::size_t n, std::string_view field) {
    if (!want(n, field)) return {};
    const auto s = b_.subspan(pos_, n);
    pos_ += n;
    return s;
}

void Reader::skip(std::size_t n, std::string_view field) {
    if (!want(n, field)) return;
    pos_ += n;
}

Reader Reader::sub(std::size_t n, std::string_view field) {
    const auto s = take(n, field);
    return Reader(s);
}

}  // namespace netlab::openflow

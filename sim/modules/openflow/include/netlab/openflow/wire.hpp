// OpenFlow 1.3 wire primitives: the common header, the protocol's own enums, and a
// bounds-checked big-endian reader.
//
// OURS, not a port. Open vSwitch's lib/ofp-*.c is a byte-exact codec, but each of its three
// central translation units pulls 143 of the 204 lib objects into its link closure - conntrack,
// dpif-netdev, netdev-linux, vlog, poll-loop - and needs a Python generator for 162 KB of
// generated bodies. That is a second architecture, so this product writes its own and MEASURES it
// against Open vSwitch and Ryu instead: see sim/tools/openflow/vectors/.
//
// The constants below are the protocol's, taken from the OpenFlow Switch Specification version
// 1.3.0 (wire protocol 0x04), ONF TS-006, 25 June 2012. A published specification's numbers are
// facts; the code that reads them here is this project's.
#ifndef NETLAB_OPENFLOW_WIRE_HPP
#define NETLAB_OPENFLOW_WIRE_HPP

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace netlab::openflow {

inline constexpr std::uint8_t kVersion13 = 0x04;
inline constexpr std::size_t kHeaderSize = 8;

// ofp_type (A.1). Named in full because a decoder that cannot name the type it refused is not
// much use in a log.
enum class MsgType : std::uint8_t {
    Hello = 0,
    Error = 1,
    EchoRequest = 2,
    EchoReply = 3,
    Experimenter = 4,
    FeaturesRequest = 5,
    FeaturesReply = 6,
    GetConfigRequest = 7,
    GetConfigReply = 8,
    SetConfig = 9,
    PacketIn = 10,
    FlowRemoved = 11,
    PortStatus = 12,
    PacketOut = 13,
    FlowMod = 14,
    GroupMod = 15,
    PortMod = 16,
    TableMod = 17,
    MultipartRequest = 18,
    MultipartReply = 19,
    BarrierRequest = 20,
    BarrierReply = 21,
    QueueGetConfigRequest = 22,
    QueueGetConfigReply = 23,
    RoleRequest = 24,
    RoleReply = 25,
    GetAsyncRequest = 26,
    GetAsyncReply = 27,
    SetAsync = 28,
    MeterMod = 29,
};
std::string_view to_string(MsgType t);
bool is_known_type(std::uint8_t t);

// ofp_error_type (A.4.4) and the codes this decoder can itself raise. The corpus names these by
// symbol in its expected text, so they are the vocabulary a refusal has to speak.
enum class ErrType : std::uint16_t {
    HelloFailed = 0,
    BadRequest = 1,
    BadAction = 2,
    BadInstruction = 3,
    BadMatch = 4,
    FlowModFailed = 5,
    GroupModFailed = 6,
    PortModFailed = 7,
    TableModFailed = 8,
    QueueOpFailed = 9,
    SwitchConfigFailed = 10,
    RoleRequestFailed = 11,
    MeterModFailed = 12,
    TableFeaturesFailed = 13,
    Experimenter = 0xffff,
};

enum class BadRequestCode : std::uint16_t {
    BadVersion = 0,
    BadType = 1,
    BadMultipart = 2,
    BadExperimenter = 3,
    BadExpType = 4,
    EPerm = 5,
    BadLen = 6,
    BufferEmpty = 7,
    BufferUnknown = 8,
    BadTableId = 9,
    IsSlave = 10,
    BadPort = 11,
    BadPacket = 12,
    MultipartBufferOverflow = 13,
};

enum class MeterModFailedCode : std::uint16_t {
    Unknown = 0,
    MeterExists = 1,
    InvalidMeter = 2,
    UnknownMeter = 3,
    BadCommand = 4,
    BadFlags = 5,
    BadRate = 6,
    BadBurst = 7,
    BadBand = 8,
    BadBandValue = 9,
    OutOfMeters = 10,
    OutOfBands = 11,
};

enum class BadMatchCode : std::uint16_t {
    BadType = 0,
    BadLen = 1,
    BadTag = 2,
    BadDlAddrMask = 3,
    BadNwAddrMask = 4,
    BadWildcards = 5,
    BadField = 6,
    BadValue = 7,
    BadMask = 8,
    BadPrereq = 9,
    DupField = 10,
    EPerm = 11,
};

enum class BadActionCode : std::uint16_t {
    BadType = 0,
    BadLen = 1,
    BadExperimenter = 2,
    BadExpType = 3,
    BadOutPort = 4,
    BadArgument = 5,
    EPerm = 6,
    TooMany = 7,
    BadQueue = 8,
    BadOutGroup = 9,
    MatchInconsistent = 10,
    UnsupportedOrder = 11,
    BadTag = 12,
    BadSetType = 13,
    BadSetLen = 14,
    BadSetArgument = 15,
};

// A.4.4 ofp_flow_mod_failed_code. Added for the datapath: the decoder never needed it, because a
// flow-mod that decodes is a flow-mod the TABLE then judges, and these are the table's verdicts.
enum class FlowModFailedCode : std::uint16_t {
    Unknown = 0,
    TableFull = 1,
    BadTableId = 2,
    Overlap = 3,
    EPerm = 4,
    BadTimeout = 5,
    BadCommand = 6,
    BadFlags = 7,
};

enum class BadInstructionCode : std::uint16_t {
    UnknownInst = 0,
    UnsupInst = 1,
    BadTableId = 2,
    UnsupMetadata = 3,
    UnsupMetadataMask = 4,
    BadExperimenter = 5,
    BadExpType = 6,
    BadLen = 7,
    EPerm = 8,
};

// Why a decode stopped. `type`/`code` are the protocol's own, so a switch refusing a message can
// put them straight into an ofp_error_msg; `where` is ours and says which field or nesting level
// gave up, because "OFPBRC_BAD_LEN" on its own has cost this project time before.
struct DecodeError {
    ErrType type = ErrType::BadRequest;
    std::uint16_t code = static_cast<std::uint16_t>(BadRequestCode::BadLen);
    std::string where;

    std::string str() const;
};
DecodeError bad_len(std::string where);
DecodeError bad_request(BadRequestCode c, std::string where);
std::string_view err_type_name(ErrType t);
// The symbol the specification gives a (type, code) pair - "OFPBRC_BAD_LEN" and so on. The
// corpus's expected text names errors this way, so the test gate compares against this.
std::string err_symbol(ErrType t, std::uint16_t code);

// ofp_port_no (A.2.1), the reserved values. Only the ones a decoder has to recognise.
inline constexpr std::uint32_t kPortMax = 0xffffff00;
inline constexpr std::uint32_t kPortInPort = 0xfffffff8;
inline constexpr std::uint32_t kPortTable = 0xfffffff9;
inline constexpr std::uint32_t kPortNormal = 0xfffffffa;
inline constexpr std::uint32_t kPortFlood = 0xfffffffb;
inline constexpr std::uint32_t kPortAll = 0xfffffffc;
inline constexpr std::uint32_t kPortController = 0xfffffffd;
inline constexpr std::uint32_t kPortLocal = 0xfffffffe;
inline constexpr std::uint32_t kPortAny = 0xffffffff;

inline constexpr std::uint32_t kBufferNone = 0xffffffff;
inline constexpr std::uint32_t kGroupAny = 0xffffffff;
inline constexpr std::uint8_t kTableAll = 0xff;
inline constexpr std::uint16_t kControllerMaxLenNoBuffer = 0xffff;

// A big-endian cursor over a message. Every read is bounds-checked and reports the field name it
// was reading, because an off-by-one inside a nested TLV is otherwise indistinguishable from a
// truncated message.
class Reader {
  public:
    explicit Reader(std::span<const std::byte> bytes) : b_(bytes) {}

    std::size_t offset() const { return pos_; }
    std::size_t size() const { return b_.size(); }
    std::size_t remaining() const { return b_.size() - pos_; }
    bool empty() const { return pos_ >= b_.size(); }
    const DecodeError* error() const { return err_ ? &*err_ : nullptr; }
    bool ok() const { return !err_.has_value(); }

    std::uint8_t u8(std::string_view field);
    std::uint16_t u16(std::string_view field);
    std::uint32_t u32(std::string_view field);
    std::uint64_t u64(std::string_view field);
    // Raw bytes, borrowed from the message. Empty and an error set when short.
    std::span<const std::byte> take(std::size_t n, std::string_view field);
    void skip(std::size_t n, std::string_view field);
    // Padding must be present but its content is not checked: the specification requires zeroes
    // and real switches have been known to send otherwise, and refusing the message over padding
    // helps nobody.
    void pad(std::size_t n) { skip(n, "pad"); }

    // A sub-reader over the next `n` bytes, for a nested structure whose length field bounds it.
    // The parent advances past them, so a nested decode that stops early cannot silently leave
    // the parent misaligned.
    Reader sub(std::size_t n, std::string_view field);

    void fail(DecodeError e);

  private:
    bool want(std::size_t n, std::string_view field);

    std::span<const std::byte> b_;
    std::size_t pos_ = 0;
    std::optional<DecodeError> err_;
};

// The common header, decoded on its own: every message starts here and the framing rules are
// checked before any body is looked at.
struct Header {
    std::uint8_t version = 0;
    std::uint8_t type = 0;
    std::uint16_t length = 0;
    std::uint32_t xid = 0;
};

}  // namespace netlab::openflow

#endif

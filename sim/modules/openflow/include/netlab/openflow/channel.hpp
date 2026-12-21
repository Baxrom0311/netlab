// The OpenFlow 1.3 controller channel: framing a TCP byte stream, the hello handshake, and the
// echo liveness check whose timeout is what tells a switch its controller has gone.
//
// Provenance: our own code, written against ONF TS-006 (OpenFlow 1.3.0, 25 June 2012).
//
// WHY THIS IS A CLASS AND NOT THE PROCESS MODEL. Everything here is a pure function of (state,
// event) and returns the messages to send rather than sending them, so the handshake, the
// framing and the timeout can be tested without a kernel, a node or a TCP stack. `of_channel_v13`
// in channel_model.hpp is the thin process model that drives it.
//
// ---- 1. TCP IS A BYTE STREAM, AND THAT IS THE FIRST THING A REAL CHANNEL GETS WRONG ----
//
// 6.3 says the switch "initiates a standard TLS or TCP connection to the controller". A TCP
// connection delivers bytes, not messages: one segment may carry three messages and half of a
// fourth, and a 64 KiB multipart reply arrives in many. So `StreamFramer` buffers and only hands
// a message up once `header.length` bytes are present. The distinction that matters is between
// "this message is not all here yet" and "this message is malformed" - the decoder reports both a
// truncated message and a short buffer as OFPBRC_BAD_LEN, and a channel that treated the first as
// an error would drop a legitimate controller's traffic whenever a message spanned two segments.
// `StreamFramer` therefore checks the length itself before calling `decode`.
//
// ---- 2. THE HANDSHAKE (6.3.1) ----
//
//   "When an OpenFlow connection is first established, each side of the connection must
//    immediately send an OFPT_HELLO message with the version field set to the highest OpenFlow
//    protocol version supported by the sender. Upon receipt of this message, the recipient may
//    calculate the OpenFlow protocol version to be used as the smaller of the version number that
//    it sent and the one that it received."
//
//   "If the negotiated version is supported by the recipient, then the connection proceeds.
//    Otherwise, the recipient must reply with an OFPT_ERROR message with a type field of
//    OFPET_HELLO_FAILED, a code field of OFPHFC_COMPATIBLE, and optionally an ASCII string
//    explaining the situation in data, and then terminate the connection."
//
//   THE DOCUMENT CONTRADICTS ITSELF HERE, and this is the code the contradiction is about. The
//   prose names `OFPHFC_COMPATIBLE`, at 6.3.1 and again in B.6.16's restatement of it. No such
//   enumerator exists: A.4.4's `ofp_hello_failed_code` defines exactly two, and the token
//   `OFPHFC_COMPATIBLE` appears nowhere else in all 6023 lines of the document -
//
//       enum ofp_hello_failed_code {
//           OFPHFC_INCOMPATIBLE = 0,    /* No compatible version. */
//           OFPHFC_EPERM        = 1,    /* Permissions error. */
//       };
//
//   so the prose names a code that cannot be sent. The only reading that works is
//   OFPHFC_INCOMPATIBLE (0), whose own comment is "No compatible version" - the thing that has
//   just happened. We send 0 and record here that the prose asked for a name that is not in the
//   header, rather than inventing a third code or quietly treating the two as synonyms.
//
//   "Implementations must be prepared to receive a hello message that includes a body, ignoring
//    its contents, to allow for later extensions." (B.6.16)
//
// This switch supports 1.3 and only 1.3, so min(4, theirs) is 4 exactly when theirs >= 4. A hello
// announcing version 1 negotiates to 1, which this switch does not support, so it is the hello
// failure above - not a BAD_VERSION error, which is the answer to a non-hello message on a
// negotiated connection.
//
// The handshake then continues with OFPT_FEATURES_REQUEST / OFPT_FEATURES_REPLY, which the
// CONTROLLER sends; a switch waits for it rather than asking. `handshake_complete` is therefore
// true once the features reply has gone out, and the datapath id the controller learns from it is
// the switch's identity on the channel.
//
// ---- 3. ECHO IS WHAT MAKES THE CONNECTION REAL (6.3.5, 6.3.2) ----
//
//   "Echo request/reply messages can be sent from either the switch or the controller, and must
//    return an echo reply. They are mainly used to verify the liveness of a controller-switch
//    connection, and may as well be used to measure its latency or bandwidth." (6.3.5)
//
//   "In the case that a switch loses contact with all controllers, as a result of echo request
//    timeouts, TLS session timeouts, or other disconnections, the switch should immediately enter
//    either 'fail secure mode' or 'fail standalone mode' [...] In 'fail secure mode', the only
//    change to switch behavior is that packets and messages destined to the controllers are
//    dropped. Flow entries should continue to expire according to their timeouts in 'fail secure
//    mode'." (6.3.2)
//
// The specification states NO numeric interval and NO numeric timeout, so both are configured
// attributes rather than constants: `echo_interval_ns` and `echo_timeout_ns`. A channel with
// `echo_interval_ns == 0` sends no echoes and therefore never detects a dead controller, which is
// a legitimate configuration and not the default.
//
// ---- 4. THE PORT (6.3.3) IS A DISAGREEMENT WORTH NAMING ----
//
// OpenFlow 1.3.0 says the controller "is located by default on TCP port 6633" (6.3.3), and B.7.11
// records "6633/TCP is now the recommended default OpenFlow Port. Long term the goal is to get a
// IANA approved port for OpenFlow." IANA later assigned 6653, and that is what Open vSwitch, Ryu
// and every deployment since default to. `kControllerPortIana` (6653) is this module's default
// because the owner's requirement is that it be like real life; `kControllerPortSpec13` (6633) is
// what the 1.3.0 document says, is recorded here so the disagreement is answerable, and is what a
// scenario reproducing the document should configure.
//
// DETERMINISM. No hashed containers, no clock of its own: every function takes `now` from the
// caller, so the channel cannot observe anything the simulation did not give it. Nothing here is
// keyed on a pointer or an address.
#ifndef NETLAB_OPENFLOW_CHANNEL_HPP
#define NETLAB_OPENFLOW_CHANNEL_HPP

#include <cstdint>
#include <deque>
#include <optional>
#include <span>
#include <string>
#include <vector>

#include "netlab/openflow/decode.hpp"
#include "netlab/openflow/encode.hpp"
#include "netlab/openflow/flow_table.hpp"
#include "netlab/openflow/messages.hpp"

namespace netlab::openflow {

// 6.3.3 and B.7.11: see section 4 of the file comment. Both are named, neither is assumed.
inline constexpr std::uint16_t kControllerPortSpec13 = 6633;
inline constexpr std::uint16_t kControllerPortIana = 6653;

// A.4.4 OFPET_HELLO_FAILED and its codes.
inline constexpr std::uint16_t kHelloFailedIncompatible = 0;  // OFPHFC_INCOMPATIBLE
inline constexpr std::uint16_t kHelloFailedEperm = 1;         // OFPHFC_EPERM

// Reassembles OpenFlow messages out of a TCP byte stream. See section 1 of the file comment: the
// whole point is that "not here yet" is not "malformed".
class StreamFramer {
  public:
    // Appends received bytes. Nothing is decoded here; `next` does that one message at a time.
    void feed(std::span<const std::byte> bytes);

    // What `next` returned.
    enum class Status : std::uint8_t {
        Message,     // `message` holds a decoded message and the bytes were consumed
        NeedMore,    // the buffer holds the start of a message but not all of it
        Empty,       // the buffer is empty
        Error,       // the bytes are not a well-formed OpenFlow message; `error` says why, and
                     // the framer is poisoned: 6.3 gives no way to resynchronise a byte stream
    };
    struct Next {
        Status status = Status::Empty;
        std::optional<Message> message;
        std::optional<DecodeError> error;
    };
    Next next();

    std::size_t buffered() const { return buf_.size() - pos_; }
    bool poisoned() const { return poisoned_; }
    std::uint64_t messages() const { return messages_; }
    std::uint64_t bytes_in() const { return bytes_in_; }

  private:
    std::vector<std::byte> buf_;
    std::size_t pos_ = 0;
    bool poisoned_ = false;
    std::uint64_t messages_ = 0;
    std::uint64_t bytes_in_ = 0;
};

// 6.3.2's two modes, plus the state before a controller has ever been reached.
enum class ChannelState : std::uint8_t {
    Idle,        // no TCP connection yet
    HelloSent,   // our hello has gone out, theirs has not arrived
    Negotiated,  // versions agree; waiting for the controller's features request
    Established, // the features reply has gone out: the channel is up
    Failed,      // 6.3.2: contact lost, or the handshake failed
};
std::string_view to_string(ChannelState s);

// 6.3.2. Which of the two the switch enters on losing contact is "depending upon the switch
// implementation and configuration", so it is configured.
enum class FailMode : std::uint8_t {
    Secure,      // "packets and messages destined to the controllers are dropped"
    Standalone,  // "the switch processes all packets using the OFPP_NORMAL reserved port"
};
std::string_view to_string(FailMode m);

struct ChannelConfig {
    std::uint16_t controller_port = kControllerPortIana;
    // 0 disables echoes entirely, and then nothing detects a dead controller. Not the default.
    std::uint64_t echo_interval_ns = 5'000'000'000ULL;   // 5 s
    std::uint64_t echo_timeout_ns = 15'000'000'000ULL;   // 15 s
    FailMode fail_mode = FailMode::Secure;
    // What the features reply tells the controller about this switch.
    std::uint64_t datapath_id = 0;
    std::uint8_t n_tables = 1;
    std::uint32_t n_buffers = 0;
    std::uint32_t capabilities = 0;
};

// What the channel wants done, in order. Returned rather than performed so the logic is testable
// without a kernel.
struct ChannelActions {
    std::vector<Message> send;
    bool close = false;         // terminate the connection (6.3.1's "and then terminate")
    bool lost = false;          // 6.3.2: contact lost, enter the configured fail mode
    std::vector<std::string> log;  // one line per thing worth tracing, in order
};

class ControllerChannel {
  public:
    explicit ControllerChannel(ChannelConfig cfg) : cfg_(cfg) {}

    const ChannelConfig& config() const { return cfg_; }
    ChannelState state() const { return state_; }
    bool established() const { return state_ == ChannelState::Established; }
    std::uint8_t negotiated_version() const { return version_; }
    std::uint64_t echoes_sent() const { return echoes_sent_; }
    std::uint64_t echoes_answered() const { return echoes_answered_; }
    std::uint64_t messages_in() const { return framer_.messages(); }
    std::uint64_t messages_out() const { return messages_out_; }
    const StreamFramer& framer() const { return framer_; }

    // The TCP connection came up: 6.3.1's "must immediately send an OFPT_HELLO".
    ChannelActions connected(TimeNs now);
    // Bytes arrived on the connection. Every complete message in them is handled, in order.
    ChannelActions received(std::span<const std::byte> bytes, TimeNs now);
    // The channel's own timer fired: send an echo if one is due, declare the connection lost if
    // an outstanding echo has gone unanswered for longer than the timeout.
    ChannelActions tick(TimeNs now);
    // The TCP connection went away under us.
    ChannelActions closed(TimeNs now);

    // When the model should next be woken. 0 means never (echoes disabled, or no connection).
    TimeNs next_wake(TimeNs now) const;

    // Messages the switch wants to send to the controller, stamped with a fresh xid. A switch's
    // own xids must not collide with the controller's replies, and the specification says only
    // that a reply copies the request's xid, so the switch owns its own counter.
    Message outgoing(MsgType type, Body body);

    // What a message the channel could not handle should be answered with. Public because the
    // datapath reuses it for the messages it handles itself.
    Message error_for(const Message& m, std::uint16_t type, std::uint16_t code, std::string why);

    // Set by the datapath so the channel can hand it everything that is not hello/echo/features.
    // A std::function would be a pointer compared by nothing, so this is a plain interface.
    struct Handler {
        virtual ~Handler() = default;
        // Returns the replies, if any. Appends trace lines to `log`.
        virtual std::vector<Message> on_controller_message(const Message& m, TimeNs now,
                                                           std::vector<std::string>& log) = 0;
    };
    void set_handler(Handler* h) { handler_ = h; }

  private:
    void handle(const Message& m, TimeNs now, ChannelActions& out);

    ChannelConfig cfg_;
    ChannelState state_ = ChannelState::Idle;
    StreamFramer framer_;
    Handler* handler_ = nullptr;
    std::uint8_t version_ = 0;
    std::uint32_t next_xid_ = 1;
    std::uint64_t messages_out_ = 0;
    std::uint64_t echoes_sent_ = 0;
    std::uint64_t echoes_answered_ = 0;
    // The one outstanding echo, with the time it went out. One at a time on purpose: a switch
    // that pipelines echoes cannot say which one was lost.
    std::optional<std::uint32_t> echo_outstanding_;
    TimeNs echo_sent_at_ = 0;
    TimeNs last_echo_ = 0;
};

}  // namespace netlab::openflow

#endif

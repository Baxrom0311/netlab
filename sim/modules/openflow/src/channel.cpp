#include "netlab/openflow/channel.hpp"

#include <algorithm>
#include <utility>

namespace netlab::openflow {

std::string_view to_string(ChannelState s) {
    switch (s) {
        case ChannelState::Idle: return "idle";
        case ChannelState::HelloSent: return "hello-sent";
        case ChannelState::Negotiated: return "negotiated";
        case ChannelState::Established: return "established";
        case ChannelState::Failed: return "failed";
    }
    return "?";
}

std::string_view to_string(FailMode m) {
    switch (m) {
        case FailMode::Secure: return "fail-secure";
        case FailMode::Standalone: return "fail-standalone";
    }
    return "?";
}

// ---- StreamFramer -----------------------------------------------------------------------------

void StreamFramer::feed(std::span<const std::byte> bytes) {
    bytes_in_ += bytes.size();
    // Compact first, so a long-lived connection does not grow the buffer without bound. The
    // threshold is "everything consumed" plus a cheap check, not a tuning parameter.
    if (pos_ > 0 && pos_ == buf_.size()) {
        buf_.clear();
        pos_ = 0;
    } else if (pos_ > 4096) {
        buf_.erase(buf_.begin(), buf_.begin() + static_cast<std::ptrdiff_t>(pos_));
        pos_ = 0;
    }
    buf_.insert(buf_.end(), bytes.begin(), bytes.end());
}

StreamFramer::Next StreamFramer::next() {
    Next n;
    if (poisoned_) {
        n.status = Status::Error;
        n.error = bad_len("the framer is poisoned: an earlier message could not be framed and a "
                          "byte stream gives no way to resynchronise");
        return n;
    }
    const std::size_t have = buffered();
    if (have == 0) {
        n.status = Status::Empty;
        return n;
    }
    // THE WHOLE POINT OF THIS CLASS. The length is read here, before `decode` is called, so that
    // a message not yet fully arrived is NeedMore and not the OFPBRC_BAD_LEN that `frame` would
    // report for the same bytes. See section 1 of channel.hpp.
    if (have < kHeaderSize) {
        n.status = Status::NeedMore;
        return n;
    }
    const std::span<const std::byte> view(buf_.data() + pos_, have);
    const auto len = static_cast<std::size_t>(
        (std::to_integer<std::uint16_t>(view[2]) << 8) | std::to_integer<std::uint16_t>(view[3]));
    if (len < kHeaderSize) {
        // A length that cannot even include its own header is not "more to come": no number of
        // further bytes makes it well-formed, so this is the one length failure the framer keeps.
        poisoned_ = true;
        n.status = Status::Error;
        n.error = bad_len("header.length " + std::to_string(len) + " is smaller than the 8-byte header");
        return n;
    }
    if (have < len) {
        n.status = Status::NeedMore;
        return n;
    }
    std::size_t consumed = 0;
    auto m = decode(view.subspan(0, len), &consumed);
    // Consume regardless: a malformed body is still a framed message, and 6.4 answers it with an
    // error on the connection rather than by dropping the connection's framing.
    pos_ += len;
    if (!m) {
        n.status = Status::Error;
        n.error = m.error();
        return n;
    }
    ++messages_;
    n.status = Status::Message;
    n.message = std::move(*m);
    return n;
}

// ---- ControllerChannel ------------------------------------------------------------------------

Message ControllerChannel::outgoing(MsgType type, Body body) {
    Message m;
    m.type = type;
    m.header.version = kVersion13;
    m.header.type = static_cast<std::uint8_t>(type);
    m.header.xid = next_xid_++;
    m.body = std::move(body);
    ++messages_out_;
    return m;
}

Message ControllerChannel::error_for(const Message& in, std::uint16_t type, std::uint16_t code,
                                     std::string why) {
    ErrorMsg e;
    e.type = type;
    e.code = code;
    // A.4.4: "the variable-length data field [...] contains at least 64 bytes of the failed
    // request". We attach the failed message's own header, which is what the receiver needs to
    // tie the error to a request, plus the explanation the specification permits.
    const std::vector<std::byte> hdr = encode(in);
    e.data.assign(hdr.begin(), hdr.begin() + static_cast<std::ptrdiff_t>(std::min<std::size_t>(hdr.size(), 64)));
    for (const char c : why) e.data.push_back(static_cast<std::byte>(c));
    Message m;
    m.type = MsgType::Error;
    m.header.version = kVersion13;
    m.header.type = static_cast<std::uint8_t>(MsgType::Error);
    // "the xid of a reply is copied from the request it answers" - an error names what failed.
    m.header.xid = in.header.xid;
    m.body = std::move(e);
    ++messages_out_;
    return m;
}

ChannelActions ControllerChannel::connected(TimeNs now) {
    ChannelActions out;
    framer_ = StreamFramer{};
    version_ = 0;
    echo_outstanding_.reset();
    last_echo_ = now;
    state_ = ChannelState::HelloSent;
    // 6.3.1: "must immediately send an OFPT_HELLO message with the version field set to the
    // highest OpenFlow protocol version supported by the sender". Ours is 1.3 (0x04), and the
    // hello has no body.
    out.send.push_back(outgoing(MsgType::Hello, Opaque{}));
    out.log.emplace_back("of_channel: connected, hello sent (version 0x04)");
    return out;
}

ChannelActions ControllerChannel::closed(TimeNs now) {
    (void)now;
    ChannelActions out;
    if (state_ != ChannelState::Failed) {
        out.lost = true;
        out.log.emplace_back("of_channel: connection closed, entering " +
                             std::string(to_string(cfg_.fail_mode)) + " (6.3.2)");
    }
    state_ = ChannelState::Failed;
    echo_outstanding_.reset();
    return out;
}

ChannelActions ControllerChannel::received(std::span<const std::byte> bytes, TimeNs now) {
    ChannelActions out;
    framer_.feed(bytes);
    for (;;) {
        StreamFramer::Next n = framer_.next();
        if (n.status == StreamFramer::Status::Empty || n.status == StreamFramer::Status::NeedMore) break;
        if (n.status == StreamFramer::Status::Error) {
            out.log.emplace_back("of_channel: " + (n.error ? n.error->str() : std::string("framing failed")));
            // A body that would not decode is answered; a length that cannot be framed at all
            // poisons the stream and the connection has to go, because 6.3 gives no resynch rule.
            if (framer_.poisoned()) {
                out.close = true;
                out.lost = true;
                state_ = ChannelState::Failed;
            }
            break;
        }
        handle(*n.message, now, out);
        if (out.close) break;
    }
    return out;
}

void ControllerChannel::handle(const Message& m, TimeNs now, ChannelActions& out) {
    // 6.3.1's version negotiation happens on the hello and nowhere else. Until it has happened a
    // message of any other type cannot be trusted to mean what this version says it means.
    if (m.type == MsgType::Hello) {
        // "Implementations must be prepared to receive a hello message that includes a body,
        // ignoring its contents" - the decoder already accepted whatever body it had.
        const std::uint8_t theirs = m.header.version;
        version_ = std::min<std::uint8_t>(kVersion13, theirs);
        if (version_ != kVersion13) {
            // "Otherwise, the recipient must reply with an OFPT_ERROR [...] and then terminate
            // the connection." On the code sent, see channel.hpp section 2.
            out.send.push_back(error_for(m, static_cast<std::uint16_t>(ErrType::HelloFailed),
                                         kHelloFailedIncompatible,
                                         "this switch speaks OpenFlow 1.3 (0x04) only"));
            out.close = true;
            out.lost = true;
            state_ = ChannelState::Failed;
            out.log.emplace_back("of_channel: hello negotiated version 0x" +
                                 std::to_string(static_cast<unsigned>(version_)) +
                                 ", unsupported; connection terminated (6.3.1)");
            return;
        }
        state_ = ChannelState::Negotiated;
        last_echo_ = now;
        out.log.emplace_back("of_channel: hello received, version 0x04 negotiated");
        return;
    }
    if (state_ == ChannelState::HelloSent || state_ == ChannelState::Idle) {
        // Nothing may precede the hello. The decoder would have refused a version other than 4
        // already, so this is a well-formed 1.3 message arriving out of order.
        out.send.push_back(error_for(m, static_cast<std::uint16_t>(ErrType::BadRequest),
                                     static_cast<std::uint16_t>(BadRequestCode::BadType),
                                     "no hello has been exchanged yet (6.3.1)"));
        out.log.emplace_back("of_channel: " + std::string(to_string(m.type)) +
                             " arrived before the hello exchange");
        return;
    }

    switch (m.type) {
        case MsgType::EchoRequest: {
            // 6.3.5: "must return an echo reply". The reply copies the request's xid AND its body:
            // A.5.2 says the request's "data" is "arbitrary-length data field [...] might be used
            // to hold a timestamp", and a reply that dropped it would make the controller's
            // latency measurement meaningless.
            Message reply;
            reply.type = MsgType::EchoReply;
            reply.header.version = kVersion13;
            reply.header.type = static_cast<std::uint8_t>(MsgType::EchoReply);
            reply.header.xid = m.header.xid;
            reply.body = m.body;
            ++messages_out_;
            out.send.push_back(std::move(reply));
            return;
        }
        case MsgType::EchoReply: {
            if (echo_outstanding_ && *echo_outstanding_ == m.header.xid) {
                echo_outstanding_.reset();
                ++echoes_answered_;
                out.log.emplace_back("of_channel: echo reply xid " + std::to_string(m.header.xid) +
                                     " after " + std::to_string(now - echo_sent_at_) + " ns");
            }
            // An unmatched echo reply is not an error: the controller may answer an echo this
            // switch has already given up on, and 6.3.5 puts no requirement on the xid beyond the
            // reply copying it.
            return;
        }
        case MsgType::FeaturesRequest: {
            SwitchFeatures f;
            f.datapath_id = cfg_.datapath_id;
            f.n_buffers = cfg_.n_buffers;
            f.n_tables = cfg_.n_tables;
            f.auxiliary_id = 0;  // 6.3.6: 0 is the main connection
            f.capabilities = cfg_.capabilities;
            Message reply;
            reply.type = MsgType::FeaturesReply;
            reply.header.version = kVersion13;
            reply.header.type = static_cast<std::uint8_t>(MsgType::FeaturesReply);
            reply.header.xid = m.header.xid;
            reply.body = f;
            ++messages_out_;
            out.send.push_back(std::move(reply));
            if (state_ != ChannelState::Established) {
                state_ = ChannelState::Established;
                out.log.emplace_back("of_channel: features reply sent, datapath 0x" +
                                     std::to_string(cfg_.datapath_id) + ", channel established");
            }
            return;
        }
        default: break;
    }

    if (handler_ == nullptr) {
        out.send.push_back(error_for(m, static_cast<std::uint16_t>(ErrType::BadRequest),
                                     static_cast<std::uint16_t>(BadRequestCode::BadType),
                                     "this channel has no datapath attached"));
        return;
    }
    for (Message& reply : handler_->on_controller_message(m, now, out.log)) {
        ++messages_out_;
        out.send.push_back(std::move(reply));
    }
}

ChannelActions ControllerChannel::tick(TimeNs now) {
    ChannelActions out;
    if (state_ == ChannelState::Idle || state_ == ChannelState::Failed) return out;
    if (cfg_.echo_interval_ns == 0) return out;  // echoes disabled: see channel.hpp section 3

    if (echo_outstanding_) {
        if (cfg_.echo_timeout_ns != 0 && now >= echo_sent_at_ + cfg_.echo_timeout_ns) {
            // 6.3.2: "In the case that a switch loses contact with all controllers, as a result of
            // echo request timeouts [...] the switch should immediately enter either 'fail secure
            // mode' or 'fail standalone mode'".
            out.lost = true;
            out.close = true;
            state_ = ChannelState::Failed;
            out.log.emplace_back("of_channel: echo xid " + std::to_string(*echo_outstanding_) +
                                 " unanswered for " + std::to_string(now - echo_sent_at_) +
                                 " ns, contact lost; entering " +
                                 std::string(to_string(cfg_.fail_mode)) + " (6.3.2)");
            echo_outstanding_.reset();
        }
        return out;
    }
    if (now >= last_echo_ + cfg_.echo_interval_ns) {
        Message m = outgoing(MsgType::EchoRequest, Opaque{});
        echo_outstanding_ = m.header.xid;
        echo_sent_at_ = now;
        last_echo_ = now;
        ++echoes_sent_;
        out.send.push_back(std::move(m));
    }
    return out;
}

TimeNs ControllerChannel::next_wake(TimeNs now) const {
    if (state_ == ChannelState::Idle || state_ == ChannelState::Failed) return 0;
    if (cfg_.echo_interval_ns == 0) return 0;
    if (echo_outstanding_) {
        if (cfg_.echo_timeout_ns == 0) return 0;
        const TimeNs due = echo_sent_at_ + cfg_.echo_timeout_ns;
        return due > now ? due : now;
    }
    const TimeNs due = last_echo_ + cfg_.echo_interval_ns;
    return due > now ? due : now;
}

}  // namespace netlab::openflow

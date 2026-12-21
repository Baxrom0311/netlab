// The controller channel: framing a byte stream, the hello handshake, and the echo timeout that
// is what makes a dead controller detectable.
//
// The framing tests feed the SAME bytes in every possible split, because a channel that works
// when each message arrives whole and breaks when one spans two reads is a channel that works in
// a test and fails in a simulation.
#include <catch2/catch_test_macros.hpp>

#include <span>
#include <vector>

#include "netlab/openflow/channel.hpp"
#include "netlab/openflow/encode.hpp"
#include "netlab/openflow/switch.hpp"
#include "netlab/packet/packet.hpp"

using namespace netlab::openflow;

namespace {

constexpr TimeNs kSec = 1000000000ULL;

Message msg(MsgType t, std::uint32_t xid, Body body = Opaque{}) {
    Message m;
    m.type = t;
    m.header.version = kVersion13;
    m.header.type = static_cast<std::uint8_t>(t);
    m.header.xid = xid;
    m.body = std::move(body);
    return m;
}

std::vector<std::byte> bytes_of(std::initializer_list<Message> ms) {
    std::vector<std::byte> out;
    for (const Message& m : ms) {
        const std::vector<std::byte> b = encode(m);
        out.insert(out.end(), b.begin(), b.end());
    }
    return out;
}

// A channel that has completed the handshake, so the tests that are about something else do not
// have to repeat it.
struct Up {
    ControllerChannel chan;
    explicit Up(ChannelConfig cfg = ChannelConfig{}) : chan(cfg) {
        (void)chan.connected(0);
        const std::vector<std::byte> hello = encode(msg(MsgType::Hello, 1));
        (void)chan.received(hello, 0);
        const std::vector<std::byte> fr = encode(msg(MsgType::FeaturesRequest, 2));
        (void)chan.received(fr, 0);
    }
};

}  // namespace

// =================================================================================================
// 1.  framing a byte stream
// =================================================================================================

TEST_CASE("the framer splits several messages out of one read", "[openflow][channel][framing]") {
    StreamFramer f;
    f.feed(bytes_of({msg(MsgType::Hello, 1), msg(MsgType::EchoRequest, 2),
                     msg(MsgType::FeaturesRequest, 3)}));
    std::vector<MsgType> got;
    for (;;) {
        const StreamFramer::Next n = f.next();
        if (n.status != StreamFramer::Status::Message) {
            CHECK(n.status == StreamFramer::Status::Empty);
            break;
        }
        got.push_back(n.message->type);
    }
    CHECK(got == std::vector<MsgType>{MsgType::Hello, MsgType::EchoRequest, MsgType::FeaturesRequest});
    CHECK(f.messages() == 3);
}

TEST_CASE("a message split across reads is NeedMore, not an error", "[openflow][channel][framing]") {
    // This is the distinction the whole class exists for. `decode` reports a truncated message and
    // a short buffer identically, as OFPBRC_BAD_LEN; a channel that trusted that would drop a
    // legitimate controller's traffic every time a message spanned two segments.
    const std::vector<std::byte> all = bytes_of({msg(MsgType::FeaturesRequest, 7)});
    REQUIRE(all.size() == 8);
    for (std::size_t cut = 1; cut < all.size(); ++cut) {
        StreamFramer f;
        f.feed(std::span<const std::byte>(all.data(), cut));
        const StreamFramer::Next partial = f.next();
        INFO("cut after " << cut << " of " << all.size() << " bytes");
        CHECK(partial.status == StreamFramer::Status::NeedMore);
        CHECK_FALSE(f.poisoned());
        f.feed(std::span<const std::byte>(all.data() + cut, all.size() - cut));
        const StreamFramer::Next whole = f.next();
        REQUIRE(whole.status == StreamFramer::Status::Message);
        CHECK(whole.message->header.xid == 7);
    }
}

TEST_CASE("three messages survive EVERY split of the stream into two reads",
          "[openflow][channel][framing]") {
    // The exhaustive form of the test above: a real TCP connection may break the stream anywhere,
    // and "it worked for the split I happened to try" is not evidence.
    const std::vector<std::byte> all =
        bytes_of({msg(MsgType::Hello, 1), msg(MsgType::EchoRequest, 2), msg(MsgType::BarrierRequest, 3)});
    REQUIRE(all.size() == 24);
    std::size_t splits = 0;
    for (std::size_t cut = 0; cut <= all.size(); ++cut) {
        StreamFramer f;
        f.feed(std::span<const std::byte>(all.data(), cut));
        std::vector<std::uint32_t> xids;
        auto drain = [&] {
            for (;;) {
                const StreamFramer::Next n = f.next();
                if (n.status == StreamFramer::Status::Message) {
                    xids.push_back(n.message->header.xid);
                    continue;
                }
                REQUIRE(n.status != StreamFramer::Status::Error);
                break;
            }
        };
        drain();
        f.feed(std::span<const std::byte>(all.data() + cut, all.size() - cut));
        drain();
        INFO("split at byte " << cut);
        CHECK(xids == std::vector<std::uint32_t>{1, 2, 3});
        ++splits;
    }
    CHECK(splits == 25);
}

TEST_CASE("a byte-at-a-time stream still frames, which is the worst case TCP can produce",
          "[openflow][channel][framing]") {
    const std::vector<std::byte> all =
        bytes_of({msg(MsgType::Hello, 11), msg(MsgType::EchoReply, 12)});
    StreamFramer f;
    std::vector<std::uint32_t> xids;
    for (const std::byte b : all) {
        f.feed(std::span<const std::byte>(&b, 1));
        for (;;) {
            const StreamFramer::Next n = f.next();
            if (n.status != StreamFramer::Status::Message) break;
            xids.push_back(n.message->header.xid);
        }
    }
    CHECK(xids == std::vector<std::uint32_t>{11, 12});
}

TEST_CASE("a length smaller than the header poisons the stream rather than waiting forever",
          "[openflow][channel][framing]") {
    // No number of further bytes makes header.length == 4 well-formed, so this is the one length
    // failure that is not NeedMore. 6.3 gives no way to resynchronise a byte stream, so the
    // connection has to go.
    std::vector<std::byte> bad{std::byte{0x04}, std::byte{0x00}, std::byte{0x00}, std::byte{0x04},
                               std::byte{0}, std::byte{0}, std::byte{0}, std::byte{1}};
    StreamFramer f;
    f.feed(bad);
    const StreamFramer::Next n = f.next();
    CHECK(n.status == StreamFramer::Status::Error);
    CHECK(f.poisoned());
    // And it stays poisoned: feeding good bytes afterwards must not resynchronise.
    f.feed(bytes_of({msg(MsgType::Hello, 1)}));
    CHECK(f.next().status == StreamFramer::Status::Error);
}

TEST_CASE("a framed message with a malformed body is an error but does NOT poison the stream",
          "[openflow][channel][framing]") {
    // 6.4 answers a bad message with an error on the connection. The framing was fine - the length
    // was right and the bytes were all there - so the NEXT message must still be readable.
    std::vector<std::byte> stream;
    // A FLOW_MOD whose length says 16 but whose body cannot be a flow-mod.
    const std::vector<std::byte> bad{std::byte{0x04}, std::byte{14},  std::byte{0x00}, std::byte{16},
                                     std::byte{0},    std::byte{0},   std::byte{0},    std::byte{9},
                                     std::byte{0},    std::byte{0},   std::byte{0},    std::byte{0},
                                     std::byte{0},    std::byte{0},   std::byte{0},    std::byte{0}};
    stream.insert(stream.end(), bad.begin(), bad.end());
    const std::vector<std::byte> good = encode(msg(MsgType::Hello, 42));
    stream.insert(stream.end(), good.begin(), good.end());

    StreamFramer f;
    f.feed(stream);
    const StreamFramer::Next first = f.next();
    CHECK(first.status == StreamFramer::Status::Error);
    CHECK_FALSE(f.poisoned());
    const StreamFramer::Next second = f.next();
    REQUIRE(second.status == StreamFramer::Status::Message);
    CHECK(second.message->header.xid == 42);
}

// =================================================================================================
// 2.  the handshake (6.3.1)
// =================================================================================================

TEST_CASE("the hello goes out the moment the connection is up", "[openflow][channel][hello]") {
    ControllerChannel c{ChannelConfig{}};
    const ChannelActions a = c.connected(0);
    REQUIRE(a.send.size() == 1);
    CHECK(a.send[0].type == MsgType::Hello);
    CHECK(a.send[0].header.version == kVersion13);
    CHECK(c.state() == ChannelState::HelloSent);
}

TEST_CASE("a hello with a body is accepted and its contents ignored, as B.6.16 requires",
          "[openflow][channel][hello]") {
    // "Implementations must be prepared to receive a hello message that includes a body, ignoring
    // its contents, to allow for later extensions."
    ControllerChannel c{ChannelConfig{}};
    (void)c.connected(0);
    Opaque body;
    body.body = {std::byte{0x00}, std::byte{0x01}, std::byte{0x00}, std::byte{0x08},
                 std::byte{0x00}, std::byte{0x00}, std::byte{0x00}, std::byte{0x10}};
    const ChannelActions a = c.received(encode(msg(MsgType::Hello, 1, body)), 0);
    CHECK(a.send.empty());
    CHECK_FALSE(a.close);
    CHECK(c.state() == ChannelState::Negotiated);
    CHECK(c.negotiated_version() == kVersion13);
}

TEST_CASE("the features reply carries what the switch said it is, and establishes the channel",
          "[openflow][channel][hello]") {
    ChannelConfig cfg;
    cfg.datapath_id = 0x0000000000000042ULL;
    cfg.n_tables = 3;
    cfg.n_buffers = 0;
    ControllerChannel c{cfg};
    (void)c.connected(0);
    (void)c.received(encode(msg(MsgType::Hello, 1)), 0);
    const ChannelActions a = c.received(encode(msg(MsgType::FeaturesRequest, 99)), 0);
    REQUIRE(a.send.size() == 1);
    CHECK(a.send[0].type == MsgType::FeaturesReply);
    CHECK(a.send[0].header.xid == 99);  // a reply copies the request's xid
    const SwitchFeatures* f = a.send[0].get<SwitchFeatures>();
    REQUIRE(f != nullptr);
    CHECK(f->datapath_id == 0x42);
    CHECK(f->n_tables == 3);
    CHECK(f->n_buffers == 0);
    CHECK(f->auxiliary_id == 0);  // 6.3.6: 0 is the main connection
    CHECK(c.established());
}

TEST_CASE("a message before the hello is refused, and the refusal names the reason",
          "[openflow][channel][hello]") {
    ControllerChannel c{ChannelConfig{}};
    (void)c.connected(0);  // our hello is out; theirs has not arrived
    const ChannelActions a = c.received(encode(msg(MsgType::FeaturesRequest, 5)), 0);
    REQUIRE(a.send.size() == 1);
    CHECK(a.send[0].type == MsgType::Error);
    const ErrorMsg* e = a.send[0].get<ErrorMsg>();
    REQUIRE(e != nullptr);
    CHECK(e->type == static_cast<std::uint16_t>(ErrType::BadRequest));
    CHECK(e->code == static_cast<std::uint16_t>(BadRequestCode::BadType));
}

// =================================================================================================
// 3.  the echo liveness check (6.3.5) and 6.3.2's loss of contact
// =================================================================================================

TEST_CASE("an echo request is answered, and the reply carries the request's body",
          "[openflow][channel][echo]") {
    // A.5.2's data "might be used to hold a timestamp": a reply that dropped it would make the
    // controller's latency measurement meaningless.
    Up up;
    Opaque stamp;
    stamp.body = {std::byte{0xde}, std::byte{0xad}, std::byte{0xbe}, std::byte{0xef}};
    const ChannelActions a = up.chan.received(encode(msg(MsgType::EchoRequest, 1234, stamp)), kSec);
    REQUIRE(a.send.size() == 1);
    CHECK(a.send[0].type == MsgType::EchoReply);
    CHECK(a.send[0].header.xid == 1234);
    const Opaque* body = a.send[0].get<Opaque>();
    REQUIRE(body != nullptr);
    CHECK(body->body == stamp.body);
}

TEST_CASE("the switch sends its own echo when the interval elapses", "[openflow][channel][echo]") {
    ChannelConfig cfg;
    cfg.echo_interval_ns = 5 * kSec;
    cfg.echo_timeout_ns = 15 * kSec;
    Up up{cfg};
    CHECK(up.chan.tick(4 * kSec).send.empty());  // not yet
    const ChannelActions a = up.chan.tick(5 * kSec);
    REQUIRE(a.send.size() == 1);
    CHECK(a.send[0].type == MsgType::EchoRequest);
    CHECK(up.chan.echoes_sent() == 1);
    // Only one at a time: a switch that pipelines echoes cannot say which one was lost.
    CHECK(up.chan.tick(11 * kSec).send.empty());
    CHECK(up.chan.echoes_sent() == 1);
}

TEST_CASE("an answered echo rearms, and an unanswered one loses contact after the timeout",
          "[openflow][channel][echo]") {
    ChannelConfig cfg;
    cfg.echo_interval_ns = 5 * kSec;
    cfg.echo_timeout_ns = 15 * kSec;
    Up up{cfg};
    const ChannelActions sent = up.chan.tick(5 * kSec);
    REQUIRE(sent.send.size() == 1);
    const std::uint32_t xid = sent.send[0].header.xid;

    SECTION("answered") {
        (void)up.chan.received(encode(msg(MsgType::EchoReply, xid)), 6 * kSec);
        CHECK(up.chan.echoes_answered() == 1);
        CHECK(up.chan.established());
        // The next one is due an interval after the one that was sent.
        CHECK(up.chan.tick(9 * kSec).send.empty());
        CHECK(up.chan.tick(10 * kSec).send.size() == 1);
    }
    SECTION("unanswered") {
        CHECK(up.chan.tick(19 * kSec).lost == false);  // 14 s out: inside the timeout
        const ChannelActions gone = up.chan.tick(20 * kSec);  // exactly 15 s
        CHECK(gone.lost);
        CHECK(gone.close);
        CHECK(up.chan.state() == ChannelState::Failed);
        CHECK(up.chan.echoes_answered() == 0);
        REQUIRE_FALSE(gone.log.empty());
        CHECK(gone.log.back().find("contact lost") != std::string::npos);
    }
}

TEST_CASE("an echo interval of zero disables liveness detection entirely, and that is a choice",
          "[openflow][channel][echo]") {
    // 6.3 states no numeric interval, so one had to be configured. A configuration that never
    // sends an echo never detects a dead controller: a legitimate scenario, and not the default.
    ChannelConfig cfg;
    cfg.echo_interval_ns = 0;
    Up up{cfg};
    CHECK(up.chan.tick(1000 * kSec).send.empty());
    CHECK(up.chan.next_wake(0) == 0);
    CHECK(up.chan.established());
}

TEST_CASE("next_wake asks to be woken when the echo or its timeout is due",
          "[openflow][channel][echo]") {
    ChannelConfig cfg;
    cfg.echo_interval_ns = 5 * kSec;
    cfg.echo_timeout_ns = 15 * kSec;
    Up up{cfg};
    CHECK(up.chan.next_wake(0) == 5 * kSec);
    (void)up.chan.tick(5 * kSec);
    CHECK(up.chan.next_wake(5 * kSec) == 20 * kSec);  // the timeout, not the next interval
}

TEST_CASE("the connection going away under the channel loses contact once, not twice",
          "[openflow][channel][echo]") {
    Up up;
    const ChannelActions a = up.chan.closed(kSec);
    CHECK(a.lost);
    CHECK(up.chan.state() == ChannelState::Failed);
    CHECK_FALSE(up.chan.closed(2 * kSec).lost);
}

// =================================================================================================
// 4.  the channel and the datapath together
// =================================================================================================

TEST_CASE("the channel hands everything it does not own to the datapath",
          "[openflow][channel][datapath]") {
    OfSwitch sw{SwitchConfigAttrs{}};
    Up up;
    up.chan.set_handler(&sw);
    // A flow-mod is the datapath's business, not the channel's.
    FlowMod fm;
    fm.command = FlowModCommand::Add;
    fm.priority = 1;
    const ChannelActions a = up.chan.received(encode(msg(MsgType::FlowMod, 7, fm)), kSec);
    CHECK(a.send.empty());  // an accepted flow-mod has no reply (A.3.4.1)
    CHECK(sw.counters().flows_added == 1);
    REQUIRE_FALSE(a.log.empty());
    CHECK(a.log[0].find("of_flow_mod: added") != std::string::npos);
}

TEST_CASE("a channel with no datapath refuses rather than swallowing the message",
          "[openflow][channel][datapath]") {
    Up up;  // no handler
    FlowMod fm;
    const ChannelActions a = up.chan.received(encode(msg(MsgType::FlowMod, 7, fm)), kSec);
    REQUIRE(a.send.size() == 1);
    CHECK(a.send[0].type == MsgType::Error);
}

TEST_CASE("every message in one read is handled, in the order it arrived",
          "[openflow][channel][datapath]") {
    // The case a real switch sees constantly: a controller writes its whole table in one go.
    OfSwitch sw{SwitchConfigAttrs{}};
    Up up;
    up.chan.set_handler(&sw);
    std::vector<std::byte> stream;
    for (std::uint16_t p = 1; p <= 5; ++p) {
        FlowMod fm;
        fm.command = FlowModCommand::Add;
        fm.priority = p;
        const std::vector<std::byte> b = encode(msg(MsgType::FlowMod, p, fm));
        stream.insert(stream.end(), b.begin(), b.end());
    }
    const ChannelActions a = up.chan.received(stream, kSec);
    CHECK(a.send.empty());
    CHECK(sw.counters().flow_mods == 5);
    CHECK(sw.counters().flows_added == 5);
    CHECK(sw.tables().at(0).size() == 5);
}

// =================================================================================================
// 5.  the datapath's own answers, with no kernel
// =================================================================================================

namespace {

Message flow_mod_msg(FlowModCommand cmd, std::uint16_t priority, std::uint16_t flags = 0,
                     std::uint8_t table = 0, std::uint32_t buffer = kBufferNone) {
    FlowMod fm;
    fm.command = cmd;
    fm.priority = priority;
    fm.flags = flags;
    fm.table_id = table;
    fm.buffer_id = buffer;
    return msg(MsgType::FlowMod, 1, fm);
}

const ErrorMsg* error_of(const std::vector<Message>& out) {
    return out.size() == 1 ? out[0].get<ErrorMsg>() : nullptr;
}

std::vector<Message> give(OfSwitch& sw, const Message& m, TimeNs now = kSec) {
    std::vector<std::string> log;
    return sw.on_controller_message(m, now, log);
}

}  // namespace

TEST_CASE("a flow-mod naming a buffer is refused, because this switch reports no buffers",
          "[openflow][switch]") {
    // A switch that reports n_buffers = 0 and then accepts a buffer id is lying to its controller.
    OfSwitch sw{SwitchConfigAttrs{}};
    const auto out = give(sw, flow_mod_msg(FlowModCommand::Add, 1, 0, 0, 7));
    const ErrorMsg* e = error_of(out);
    REQUIRE(e != nullptr);
    CHECK(e->type == static_cast<std::uint16_t>(ErrType::BadRequest));
    CHECK(e->code == static_cast<std::uint16_t>(BadRequestCode::BufferUnknown));
    CHECK(sw.counters().flows_added == 0);
}

TEST_CASE("a flow-mod naming a table this switch does not have is OFPFMFC_BAD_TABLE_ID",
          "[openflow][switch]") {
    // 6.4: "the switch should send an ofp_error_msg with OFPET_FLOW_MOD_FAILED type and
    // OFPFMFC_BAD_TABLE_ID code".
    OfSwitch sw{SwitchConfigAttrs{}};  // one table, id 0
    const auto out = give(sw, flow_mod_msg(FlowModCommand::Add, 1, 0, 5));
    const ErrorMsg* e = error_of(out);
    REQUIRE(e != nullptr);
    CHECK(e->type == static_cast<std::uint16_t>(ErrType::FlowModFailed));
    CHECK(e->code == static_cast<std::uint16_t>(FlowModFailedCode::BadTableId));
}

TEST_CASE("OFPTT_ALL is a delete-only table id, and an add naming it is refused",
          "[openflow][switch]") {
    OfSwitch sw{SwitchConfigAttrs{}};
    const auto add = give(sw, flow_mod_msg(FlowModCommand::Add, 1, 0, kTableAll));
    REQUIRE(error_of(add) != nullptr);
    // A delete across every table is legal and is not an error even when it matches nothing.
    const auto del = give(sw, flow_mod_msg(FlowModCommand::Delete, 0, 0, kTableAll));
    CHECK(del.empty());
}

TEST_CASE("OFPFF_CHECK_OVERLAP is answered with OFPFMFC_OVERLAP", "[openflow][switch]") {
    // 6.4 names this pair exactly. The table decides; the datapath turns its verdict into the
    // error the specification asks for.
    OfSwitch sw{SwitchConfigAttrs{}};
    CHECK(give(sw, flow_mod_msg(FlowModCommand::Add, 10)).empty());
    const auto out = give(sw, flow_mod_msg(FlowModCommand::Add, 10, kFlowModCheckOverlap));
    const ErrorMsg* e = error_of(out);
    REQUIRE(e != nullptr);
    CHECK(e->type == static_cast<std::uint16_t>(ErrType::FlowModFailed));
    CHECK(e->code == static_cast<std::uint16_t>(FlowModFailedCode::Overlap));
}

TEST_CASE("OFPFC_MODIFY is refused rather than approximated with delete-then-add",
          "[openflow][switch]") {
    // A.3.4.1 preserves a modified entry's counters and duration. Delete-then-add resets both, so
    // the approximation would be wrong in a way a controller reading flow stats would see.
    OfSwitch sw{SwitchConfigAttrs{}};
    const auto out = give(sw, flow_mod_msg(FlowModCommand::Modify, 1));
    const ErrorMsg* e = error_of(out);
    REQUIRE(e != nullptr);
    CHECK(e->code == static_cast<std::uint16_t>(FlowModFailedCode::BadCommand));
}

TEST_CASE("a flow entry whose instructions this switch cannot execute is refused at INSTALL time",
          "[openflow][switch]") {
    // 5.9: "A switch may reject a flow entry if it is unable to execute the instructions associated
    // with the flow entry. In this case, the switch must return an unsupported flow error." Doing
    // it here rather than at packet time is the point: a controller should be told when it installs
    // the entry, not discover it when a packet is silently dropped a second later.
    OfSwitch sw{SwitchConfigAttrs{}};
    FlowMod fm;
    fm.command = FlowModCommand::Add;
    Instruction in;
    in.type = InstructionType::ApplyActions;
    Action g;
    g.type = ActionType::Group;
    in.actions = {g};
    fm.instructions = {in};
    const auto out = give(sw, msg(MsgType::FlowMod, 1, fm));
    const ErrorMsg* e = error_of(out);
    REQUIRE(e != nullptr);
    CHECK(e->type == static_cast<std::uint16_t>(ErrType::BadAction));
    CHECK(e->code == static_cast<std::uint16_t>(BadActionCode::BadOutGroup));
    CHECK(sw.tables().at(0).empty());  // and nothing was installed
}

TEST_CASE("a barrier is answered, and a multipart request is refused rather than faked",
          "[openflow][switch]") {
    OfSwitch sw{SwitchConfigAttrs{}};
    const auto barrier = give(sw, msg(MsgType::BarrierRequest, 55));
    REQUIRE(barrier.size() == 1);
    CHECK(barrier[0].type == MsgType::BarrierReply);
    CHECK(barrier[0].header.xid == 55);

    Multipart mp;
    const auto stats = give(sw, msg(MsgType::MultipartRequest, 56, mp));
    const ErrorMsg* e = error_of(stats);
    REQUIRE(e != nullptr);
    CHECK(e->code == static_cast<std::uint16_t>(BadRequestCode::BadMultipart));
}

TEST_CASE("set-config is stored and get-config reports it back", "[openflow][switch]") {
    OfSwitch sw{SwitchConfigAttrs{}};
    netlab::openflow::SwitchConfig c;
    c.flags = 1;
    c.miss_send_len = 256;
    CHECK(give(sw, msg(MsgType::SetConfig, 1, c)).empty());  // A.3.2 has no reply
    const auto out = give(sw, msg(MsgType::GetConfigRequest, 2));
    REQUIRE(out.size() == 1);
    const netlab::openflow::SwitchConfig* got = out[0].get<netlab::openflow::SwitchConfig>();
    REQUIRE(got != nullptr);
    CHECK(got->flags == 1);
    CHECK(got->miss_send_len == 256);
}

TEST_CASE("a flow removal is reported only when the entry asked for it",
          "[openflow][switch][timeout]") {
    // A.4.3's OFPFF_SEND_FLOW_REM. An entry without it expires silently, which is what the flag
    // being a flag means.
    SwitchConfigAttrs cfg;
    OfSwitch sw{cfg};
    sw.set_connected(true);
    CHECK(give(sw, [] {
              FlowMod fm;
              fm.command = FlowModCommand::Add;
              fm.priority = 1;
              fm.idle_timeout = 1;
              fm.cookie = 0xaaaa;
              fm.flags = kFlowModSendFlowRem;
              return msg(MsgType::FlowMod, 1, fm);
          }(), 0)
              .empty());
    CHECK(give(sw, [] {
              FlowMod fm;
              fm.command = FlowModCommand::Add;
              fm.priority = 2;
              fm.idle_timeout = 1;
              fm.cookie = 0xbbbb;
              return msg(MsgType::FlowMod, 2, fm);  // no OFPFF_SEND_FLOW_REM
          }(), 0)
              .empty());
    REQUIRE(sw.tables().at(0).size() == 2);

    const SwitchActions acts = sw.sweep(2 * kSec);
    CHECK(sw.tables().at(0).empty());         // both expired
    REQUIRE(acts.to_controller.size() == 1);  // one reported
    const FlowRemoved* fr = acts.to_controller[0].get<FlowRemoved>();
    REQUIRE(fr != nullptr);
    CHECK(fr->cookie == 0xaaaa);
    CHECK(fr->reason == static_cast<std::uint8_t>(RemovedReason::IdleTimeout));
    CHECK(fr->duration_sec == 2);
    CHECK(acts.log.size() == 2);  // both traced, whatever the controller was told
}

TEST_CASE("with no controller nothing is sent, and the flow entries still expire",
          "[openflow][switch][timeout]") {
    // 6.3.2 fail-secure: "the only change to switch behavior is that packets and messages destined
    // to the controllers are dropped. Flow entries should continue to expire according to their
    // timeouts in 'fail secure mode'." Both halves of that sentence are checked here.
    OfSwitch sw{SwitchConfigAttrs{}};
    sw.set_connected(false);
    FlowMod fm;
    fm.command = FlowModCommand::Add;
    fm.priority = 1;
    fm.idle_timeout = 1;
    fm.flags = kFlowModSendFlowRem;
    (void)give(sw, msg(MsgType::FlowMod, 1, fm), 0);
    REQUIRE(sw.tables().at(0).size() == 1);

    const SwitchActions acts = sw.sweep(2 * kSec);
    CHECK(sw.tables().at(0).empty());       // expired: the first half
    CHECK(acts.to_controller.empty());      // and told nobody: the second half
    CHECK_FALSE(acts.log.empty());          // but it is in the trace
}

TEST_CASE("a packet-out whose data cannot be made into a frame is refused, not dropped silently",
          "[openflow][switch]") {
    // With no FrameCodec installed there is nothing to materialise the controller's bytes with, and
    // a packet-out that vanishes is indistinguishable to a controller from one that was sent.
    OfSwitch sw{SwitchConfigAttrs{}};
    PacketOut po;
    po.in_port = kPortController;
    const auto out = give(sw, msg(MsgType::PacketOut, 9, po));
    const ErrorMsg* e = error_of(out);
    REQUIRE(e != nullptr);
    CHECK(e->code == static_cast<std::uint16_t>(BadRequestCode::BadPacket));
    CHECK(sw.counters().packet_outs == 1);
}

TEST_CASE("a message this datapath does not implement is refused by name", "[openflow][switch]") {
    OfSwitch sw{SwitchConfigAttrs{}};
    std::vector<std::string> log;
    const auto out = sw.on_controller_message(msg(MsgType::GroupMod, 1, GroupMod{}), kSec, log);
    const ErrorMsg* e = error_of(out);
    REQUIRE(e != nullptr);
    CHECK(e->code == static_cast<std::uint16_t>(BadRequestCode::BadType));
    REQUIRE_FALSE(log.empty());
    CHECK(log[0].find("OFPT_GROUP_MOD") != std::string::npos);
}

namespace {

// A FrameCodec that makes an abstract packet of the right size. Enough to exercise the packet-out
// path without a kernel: the datapath's real one builds an ethernet_v2 frame, which needs a format
// registry, and the point here is what the SWITCH does with the frame, not how it was made.
class SizedFrames final : public FrameCodec {
  public:
    std::optional<netlab::packet::Packet> frame_from_bytes(
        std::span<const std::byte> data) override {
        if (data.size() < 14) return std::nullopt;
        return netlab::packet::Packet::abstract(ids_, netlab::SimTime{}, data.size() * 8);
    }
    std::vector<std::byte> frame_to_bytes(const netlab::packet::Packet&) override { return {}; }

  private:
    netlab::packet::PacketIdGenerator ids_;
};

}  // namespace

TEST_CASE("a packet-out action this switch does not implement is refused, not skipped",
          "[openflow][switch]") {
    // The same rule as the pipeline's: a frame emitted with the push_vlan silently dropped is not
    // the frame the controller asked to emit, and nothing downstream can tell.
    SizedFrames frames;
    OfSwitch sw{SwitchConfigAttrs{}};
    sw.set_frame_codec(&frames);
    sw.add_port(1);
    sw.add_port(2);
    SwitchActions pending;
    sw.set_pending(&pending);

    PacketOut po;
    po.in_port = 1;
    po.data.assign(64, std::byte{0});
    Action push;
    push.type = ActionType::PushVlan;
    push.ethertype = 0x8100;
    Action out2;
    out2.type = ActionType::Output;
    out2.port = 2;
    po.actions = {push, out2};
    std::vector<std::string> log;
    const auto refused = sw.on_controller_message(msg(MsgType::PacketOut, 9, po), kSec, log);
    REQUIRE(refused.size() == 1);
    const ErrorMsg* e = refused[0].get<ErrorMsg>();
    REQUIRE(e != nullptr);
    CHECK(e->type == static_cast<std::uint16_t>(ErrType::BadAction));
    CHECK(pending.out.empty());  // and nothing was emitted
}

TEST_CASE("a packet-out that only outputs emits one frame per resolved port",
          "[openflow][switch]") {
    SizedFrames frames;
    OfSwitch sw{SwitchConfigAttrs{}};
    sw.set_frame_codec(&frames);
    for (std::uint32_t p = 1; p <= 4; ++p) sw.add_port(p);
    SwitchActions pending;
    sw.set_pending(&pending);

    PacketOut po;
    po.in_port = 1;
    po.data.assign(64, std::byte{0});
    Action flood;
    flood.type = ActionType::Output;
    flood.port = kPortFlood;  // 4.5: every port except the ingress
    po.actions = {flood};
    std::vector<std::string> log;
    CHECK(sw.on_controller_message(msg(MsgType::PacketOut, 9, po), kSec, log).empty());
    REQUIRE(pending.out.size() == 3);
    CHECK(pending.out[0].port == 2);
    CHECK(pending.out[1].port == 3);
    CHECK(pending.out[2].port == 4);
    CHECK(sw.counters().packet_outs == 1);
}
